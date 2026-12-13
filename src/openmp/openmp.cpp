#include "openmp/openmp.h"

#include <omp.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <stdexcept>

using namespace std;

namespace phe {

// OpenMP histogram equalization. Same three stages, same formulas and same
// timing boundaries as equalizeSequential(), so the output pixels are
// identical and the stage times can be compared directly:
//   1. Histogram  - parallel: private histogram per thread, then merged.
//   2. CDF + LUT  - CDF is a sequential prefix sum (256 dependent additions);
//                   the LUT is a parallel loop over the 256 bins.
//   3. Transform  - parallel loop over the pixels.
//
// MSVC supports only OpenMP 2.0 (docs/implementation_notes.md): loop indices
// are signed, and there are no array reductions (the merge is written out).

namespace {

// The private histograms are rows of one buffer. A row of 256 64-bit counters
// is 2048 bytes, exactly 32 cache lines of 64 bytes. Padding each row by one
// cache line (8 counters) means two threads never write to the same cache
// line, wherever the buffer starts: no false sharing.
constexpr size_t kRowStride = kBins + 64 / sizeof(uint64_t);

}  // namespace

int openmpThreadCount(size_t pixels, int requested) {
    const size_t byWork = max<size_t>(1, pixels / kMinPixelsPerThread);
    return static_cast<int>(min<size_t>(static_cast<size_t>(max(requested, 1)), byWork));
}

Histogram histogramOpenMP(const vector<unsigned char>& pixels, int threads) {
    threads = max(threads, 1);
    const ptrdiff_t count = static_cast<ptrdiff_t>(pixels.size());
    const unsigned char* in = pixels.data();

    // Allocated and zeroed once, before the parallel region, by one thread.
    vector<uint64_t> privateHistograms(static_cast<size_t>(threads) * kRowStride, 0);
    Histogram histogram{};

#pragma omp parallel num_threads(threads)
    {
        // Thread t writes only row t, so no two threads ever increment the
        // same counter: no race, and no atomics or locks are needed.
        uint64_t* mine =
            privateHistograms.data() + static_cast<size_t>(omp_get_thread_num()) * kRowStride;

        // Phase 1: count. schedule(static) gives each thread one contiguous
        // block of about count/threads pixels, read sequentially (good for
        // the cache and the hardware prefetcher). Every pixel costs the same,
        // so static is balanced without any scheduling overhead.
#pragma omp for schedule(static)
        for (ptrdiff_t i = 0; i < count; ++i) {
            ++mine[in[i]];
        }
        // The implicit barrier at the end of "omp for" guarantees that every
        // private histogram is complete before any thread starts merging.

        // Phase 2: merge, also in parallel. Each bin b is owned by exactly
        // one thread, which adds up column b over all rows:
        //   histogram[b] = row0[b] + row1[b] + ... + row(team-1)[b]
        // Different threads write different bins, so again no race. The team
        // may be smaller than `threads` (OpenMP may give fewer threads); rows
        // beyond it were never written and stay zero.
        const int team = omp_get_num_threads();
#pragma omp for schedule(static)
        for (int b = 0; b < static_cast<int>(kBins); ++b) {
            uint64_t sum = 0;
            for (int t = 0; t < team; ++t) {
                sum += privateHistograms[static_cast<size_t>(t) * kRowStride + b];
            }
            histogram[b] = sum;
        }
    }  // implicit barrier and join: `histogram` is complete here
    return histogram;
}

Lut lutOpenMP(const Cdf& cdf, uint64_t totalPixels, int threads) {
    threads = max(threads, 1);
    Lut lut{};
    // The probability P(i) = H(i)/N and the cumulative probability CDF(i)/N
    // are not stored as floating-point numbers: summing rounded probabilities
    // can floor to a different value (docs/algorithm.md). The division by N
    // is done once per bin, exactly, in 64-bit integers, which is the same
    // formula as buildLut():  LUT(i) = floor(CDF(i) * 255 / N).
    // Each bin depends only on CDF(i), so the iterations are independent.
#pragma omp parallel for num_threads(threads) schedule(static)
    for (int b = 0; b < static_cast<int>(kBins); ++b) {
        lut[b] = static_cast<unsigned char>(cdf[b] * 255 / totalPixels);
    }
    return lut;
}

Image equalizeOpenMP(const Image& input, int threads, StageTimes& times) {
    const size_t totalPixels = input.pixels.size();
    if (totalPixels == 0) {
        throw invalid_argument("equalizeOpenMP: the image has no pixels");
    }
    // Small images get fewer threads (see openmpThreadCount()).
    const int teamSize = openmpThreadCount(totalPixels, threads);
    Timer timer;

    // Stage 1: histogram (parallel)
    timer.reset();
    const Histogram histogram = histogramOpenMP(input.pixels, teamSize);
    times.histogramMs = timer.elapsedMs();

    // Stage 2: CDF and lookup table
    // CDF(i) = CDF(i-1) + H(i) depends on the previous value, so a plain
    // parallel for would be wrong. A parallel prefix sum is possible, but for
    // 256 additions it costs more than it saves, so the shared sequential
    // computeCdf() is used, exactly as in the sequential version.
    timer.reset();
    const Cdf cdf = computeCdf(histogram);
    const Lut lut = lutOpenMP(cdf, static_cast<uint64_t>(totalPixels), teamSize);
    times.cdfLutMs = timer.elapsedMs();

    // Stage 3: pixel transformation (parallel)
    // The output is allocated before the parallel region, as in the
    // sequential version. Each pixel is independent: out[i] = LUT[in[i]].
    // schedule(static): equal work per pixel, contiguous blocks per thread.
    // Each thread writes its own block, so threads share at most the one
    // cache line on each block boundary.
    timer.reset();
    Image output;
    output.width = input.width;
    output.height = input.height;
    output.channels = 1;
    output.pixels.resize(totalPixels);

    const ptrdiff_t count = static_cast<ptrdiff_t>(totalPixels);
    const unsigned char* in = input.pixels.data();
    unsigned char* out = output.pixels.data();
#pragma omp parallel for num_threads(teamSize) schedule(static)
    for (ptrdiff_t i = 0; i < count; ++i) {
        out[i] = lut[in[i]];
    }
    times.transformMs = timer.elapsedMs();

    return output;
}

}  // namespace phe
