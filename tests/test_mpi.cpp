// Usage: mpiexec -n <processes> test_mpi [image-or-folder]
// Checks the MPI version against an independent reference on synthetic images
// (including pixel counts that do not divide evenly by the number of
// processes, and fewer pixels than processes). With an argument, also checks
// that MPI and sequential give identical pixels on those real images.
// CTest runs it with 1, 2, 3, 4 and 7 processes.
#include <iostream>

#ifndef PHE_HAVE_MPI
// MPI was not found by CMake: exit code 77 makes CTest report "Skipped".
int main() {
    std::cout << "test_mpi: built without MPI\n";
    return 77;
}
#else

#include <exception>
#include <string>
#include <vector>

#include "common/image_io.h"
#include "mpi/mpi.h"
#include "sequential/sequential.h"
#include "test_helpers.h"

using namespace phe;
using test::check;

namespace {

int rank = 0;
int size = 1;

// Collective: every rank calls it; only rank 0's `input` is used, and only
// rank 0 checks the result (equalizeMpi returns it on rank 0 only).
void testImage(const std::string& name, const Image& input) {
    if (rank == 0) std::cout << name << " (" << input.width << " x " << input.height << ")\n";
    StageTimes times;
    const Image output = equalizeMpi(rank == 0 ? input : Image{}, MPI_COMM_WORLD, times);
    if (rank != 0) return;

    check(output.width == input.width && output.height == input.height &&
              output.channels == 1 && output.pixels.size() == input.pixels.size(),
          name + ": output dimensions");
    check(output.pixels == test::referenceEqualize(input.pixels), name + ": matches the reference");
    StageTimes sequentialTimes;
    check(output.pixels == equalizeSequential(input, sequentialTimes).pixels,
          name + ": identical to sequential");
    check(times.scatterMs >= 0 && times.histogramMs >= 0 && times.cdfLutMs >= 0 &&
              times.transformMs >= 0 && times.gatherMs >= 0,
          name + ": stage times filled");
}

// An empty image must make every rank throw (no rank may hang in a
// collective call waiting for the others).
void testEmptyImage() {
    if (rank == 0) std::cout << "empty image\n";
    StageTimes times;
    bool threw = false;
    try {
        equalizeMpi(Image{}, MPI_COMM_WORLD, times);
    } catch (const std::exception&) {
        threw = true;
    }
    check(threw, "rank " + std::to_string(rank) + ": empty image throws");
}

void testFiles(const std::string& path) {
    // Rank 0 lists and loads the files; the others follow its count and flags.
    std::vector<std::filesystem::path> files;
    if (rank == 0) {
        files = test::listImages(path);
        check(!files.empty(), "no images found in " + path);
    }
    int count = static_cast<int>(files.size());
    MPI_Bcast(&count, 1, MPI_INT, 0, MPI_COMM_WORLD);
    for (int i = 0; i < count; ++i) {
        Image input;
        int loaded = 1;
        if (rank == 0) {
            try {
                input = loadImage(files[i].string());
            } catch (const std::exception& error) {
                check(false, files[i].string() + ": " + error.what());
                loaded = 0;
            }
        }
        MPI_Bcast(&loaded, 1, MPI_INT, 0, MPI_COMM_WORLD);
        if (loaded) testImage(rank == 0 ? files[i].filename().string() : "", input);
    }
}

}  // namespace

int main(int argc, char** argv) {
    MPI_Init(&argc, &argv);
    MPI_Comm_rank(MPI_COMM_WORLD, &rank);
    MPI_Comm_size(MPI_COMM_WORLD, &size);
    if (rank == 0) std::cout << "MPI test with " << size << " processes\n";

    for (const auto& [name, image] : test::syntheticImages()) testImage(name, image);
    testEmptyImage();
    if (argc > 1) testFiles(argv[1]);

    // Failures can happen on any rank: add them up on every rank, so that
    // all processes return the same exit code.
    int failures = test::failures;
    int total = 0;
    MPI_Allreduce(&failures, &total, 1, MPI_INT, MPI_SUM, MPI_COMM_WORLD);
    if (rank == 0) std::cout << test::checks << " checks on rank 0, " << total << " failures\n";
    MPI_Finalize();
    return total == 0 ? 0 : 1;
}

#endif
