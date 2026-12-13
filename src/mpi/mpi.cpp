#include "mpi/mpi.h"

#include <climits>
#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <vector>

#include "common/equalization.h"
#include "common/histogram.h"

using namespace std;

namespace phe {

// MPI histogram equalization. Same three stages as the sequential version,
// plus the communication needed to share the image between the ranks:
//   Scatter:   rank 0 sends each rank its block of pixels (MPI_Scatterv).
//   1. Histogram: every rank counts its own block, then MPI_Allreduce adds
//      the local histograms, so every rank gets the full histogram.
//   2. CDF + LUT: every rank builds the same LUT from that histogram, with
//      the same shared helpers as the sequential version.
//   3. Transform: every rank maps its own block through the LUT.
//   Gather:    rank 0 collects the equalized blocks in order (MPI_Gatherv).
// Each stage starts with MPI_Barrier so all ranks start it together: waiting
// left over from the previous stage is then not counted in this one. The time
// reported for a stage is the maximum over all ranks (the slowest rank).
// Scatter also includes the dimension broadcast; Gather also includes
// allocating the output image on rank 0.
Image equalizeMpi(const Image& input, MPI_Comm comm, StageTimes& times) {
    int rank = 0;
    int size = 1;
    MPI_Comm_rank(comm, &rank);
    MPI_Comm_size(comm, &size);

    // Local time of each stage on this rank, reduced with MPI_MAX at the end.
    // The names are just array indexes: localMs[kScatter] is localMs[0], ...
    // and kStages (= 5) is the number of stages.
    enum { kScatter, kHistogram, kCdfLut, kTransform, kGather, kStages };
    double localMs[kStages] = {};
    Timer timer;

    // Scatter: distribute the pixels
    MPI_Barrier(comm);
    timer.reset();

    // Only rank 0 has the image, so it broadcasts the dimensions first.
    // If rank 0 could not load the image, it broadcasts 0 x 0.
    int dims[2] = {0, 0};
    if (rank == 0) {
        dims[0] = input.width;
        dims[1] = input.height;
    }
    MPI_Bcast(dims, 2, MPI_INT, 0, comm);
    // Multiply in 64 bits: width * height could overflow an int.
    const uint64_t totalPixels =
        static_cast<uint64_t>(dims[0]) * static_cast<uint64_t>(dims[1]);
    // Every rank checks the same broadcast values, so all of them throw here
    // together or none does (no rank is left waiting in a collective call).
    // 0 pixels means rank 0 failed to load the image. MPI_Scatterv counts
    // are int, which limits the image to INT_MAX pixels.
    if (totalPixels == 0 || totalPixels > static_cast<uint64_t>(INT_MAX)) {
        throw runtime_error("equalizeMpi: image size not supported");
    }
    const int n = static_cast<int>(totalPixels);

    // Block distribution: each rank gets n / size pixels and the first
    // n % size ranks get one more, so n does not have to divide evenly.
    // sendcounts[r] = number of pixels of rank r
    // displs[r]     = index of the first pixel of rank r in the image
    // Example: n = 10, size = 3 -> sendcounts = {4, 3, 3}, displs = {0, 4, 7}
    vector<int> sendcounts(size);
    vector<int> displs(size);
    const int base = n / size;
    const int extra = n % size;
    for (int r = 0; r < size; ++r) {
        sendcounts[r] = base + (r < extra ? 1 : 0);
        displs[r] = (r == 0) ? 0 : displs[r - 1] + sendcounts[r - 1];
    }
    const int localCount = sendcounts[rank];

    // Only the root (rank 0) reads the send buffer, so the other ranks pass
    // nullptr. A rank with 0 pixels (more ranks than pixels) receives nothing.
    vector<unsigned char> localData(localCount);
    MPI_Scatterv(rank == 0 ? input.pixels.data() : nullptr, sendcounts.data(),
                 displs.data(), MPI_UNSIGNED_CHAR, localData.data(), localCount,
                 MPI_UNSIGNED_CHAR, 0, comm);
    localMs[kScatter] = timer.elapsedMs();

    // Stage 1: histogram
    MPI_Barrier(comm);
    timer.reset();
    // Raw pointers, the same loop body as the sequential and OpenMP versions
    // (src/sequential/sequential.cpp explains why: vector[i] is slower on MSVC).
    const unsigned char* in = localData.data();
    Histogram localHistogram{};  // {} sets all 256 counters to 0
    for (int i = 0; i < localCount; ++i) {
        ++localHistogram[in[i]];
    }
    // Sum the local histograms bin by bin; every rank receives the result.
    // The counters are 64-bit (uint64_t), so the MPI type is MPI_UINT64_T;
    // kBins (256) is the number of counters.
    Histogram histogram{};
    MPI_Allreduce(localHistogram.data(), histogram.data(), static_cast<int>(kBins),
                  MPI_UINT64_T, MPI_SUM, comm);
    localMs[kHistogram] = timer.elapsedMs();

    // Stage 2: CDF and lookup table
    // Every rank needs the LUT for its own pixels, and all ranks have the same
    // histogram, so each builds the same LUT itself (only 256 values). This
    // replaces building it on rank 0 and sending it with MPI_Bcast.
    //   CDF(i) = H(0) + ... + H(i)
    //   LUT(i) = floor(CDF(i) * 255 / N)
    MPI_Barrier(comm);
    timer.reset();
    const Cdf cdf = computeCdf(histogram);
    const Lut lut = buildLut(cdf, totalPixels);
    localMs[kCdfLut] = timer.elapsedMs();

    // Stage 3: pixel transformation
    MPI_Barrier(comm);
    timer.reset();
    vector<unsigned char> localResult(localCount);
    unsigned char* out = localResult.data();
    for (int i = 0; i < localCount; ++i) {
        out[i] = lut[in[i]];
    }
    localMs[kTransform] = timer.elapsedMs();

    // Gather: collect the equalized blocks on rank 0
    // Same counts and displacements as the scatter, so every block goes back
    // to the place it came from. Only rank 0 receives, so the other ranks
    // pass nullptr as the receive buffer.
    MPI_Barrier(comm);
    timer.reset();
    Image output;
    if (rank == 0) {
        output.width = dims[0];
        output.height = dims[1];
        output.channels = 1;
        output.pixels.resize(static_cast<size_t>(n));
    }
    MPI_Gatherv(localResult.data(), localCount, MPI_UNSIGNED_CHAR,
                rank == 0 ? output.pixels.data() : nullptr, sendcounts.data(),
                displs.data(), MPI_UNSIGNED_CHAR, 0, comm);
    localMs[kGather] = timer.elapsedMs();

    // A stage ends when its slowest rank ends: report the maximum on rank 0.
    // MPI_MAX works element by element: maxMs[s] = max of localMs[s] over ranks.
    double maxMs[kStages] = {};
    MPI_Reduce(localMs, maxMs, kStages, MPI_DOUBLE, MPI_MAX, 0, comm);
    if (rank == 0) {
        times.scatterMs = maxMs[kScatter];
        times.histogramMs = maxMs[kHistogram];
        times.cdfLutMs = maxMs[kCdfLut];
        times.transformMs = maxMs[kTransform];
        times.gatherMs = maxMs[kGather];
    }

    return output;  // empty on every rank except 0
}

}  // namespace phe
