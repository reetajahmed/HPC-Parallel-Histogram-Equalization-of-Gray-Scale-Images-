// Usage: mpiexec -n <processes> test_correctness [image-or-folder]
// (default folder: the dataset, "Grayscale images")
// The three versions must give identical output pixels. For every synthetic
// and dataset image, rank 0 runs the sequential version and OpenMP at 1, 2,
// 3, 4, 8 and 16 threads, all ranks run the MPI version, and rank 0 compares
// all outputs. CTest runs it with 4 processes.
#include <iostream>

#if !defined(PHE_HAVE_OPENMP) || !defined(PHE_HAVE_MPI)
// OpenMP or MPI was not found by CMake: exit code 77 makes CTest report "Skipped".
int main() {
    std::cout << "test_correctness: needs both OpenMP and MPI\n";
    return 77;
}
#else

#include <exception>
#include <string>
#include <vector>

#include "common/image_io.h"
#include "mpi/mpi.h"
#include "openmp/openmp.h"
#include "sequential/sequential.h"
#include "test_helpers.h"

using namespace phe;
using test::check;

namespace {

int rank = 0;
int size = 1;
int compared = 0;

// Collective (see test_mpi.cpp): only rank 0's `input` is used and checked.
void compareVersions(const std::string& name, const Image& input) {
    StageTimes times;
    const Image mpiOutput = equalizeMpi(rank == 0 ? input : Image{}, MPI_COMM_WORLD, times);
    if (rank != 0) return;

    std::cout << name << '\n';
    ++compared;
    const Image sequential = equalizeSequential(input, times);
    check(sequential.pixels == test::referenceEqualize(input.pixels),
          name + ": sequential matches the reference");
    for (int threads : {1, 2, 3, 4, 8, 16}) {
        check(equalizeOpenMP(input, threads, times).pixels == sequential.pixels,
              name + ": OpenMP (" + std::to_string(threads) + " threads) == sequential");
    }
    check(mpiOutput.pixels == sequential.pixels,
          name + ": MPI (" + std::to_string(size) + " processes) == sequential");
}

}  // namespace

int main(int argc, char** argv) {
    MPI_Init(&argc, &argv);
    MPI_Comm_rank(MPI_COMM_WORLD, &rank);
    MPI_Comm_size(MPI_COMM_WORLD, &size);
    const std::string folder = argc > 1 ? argv[1] : PHE_DATASET_DIR;

    for (const auto& [name, image] : test::syntheticImages()) compareVersions(name, image);

    // Rank 0 lists and loads the files; the others follow its count and flags.
    std::vector<std::filesystem::path> files;
    if (rank == 0) {
        files = test::listImages(folder);
        check(!files.empty(), "no images found in " + folder);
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
        if (loaded) compareVersions(rank == 0 ? files[i].filename().string() : "", input);
    }

    int failures = test::failures;
    int total = 0;
    MPI_Allreduce(&failures, &total, 1, MPI_INT, MPI_SUM, MPI_COMM_WORLD);
    if (rank == 0) {
        std::cout << compared << " images compared, " << test::checks << " checks, " << total
                  << " failures\n";
    }
    MPI_Finalize();
    return total == 0 ? 0 : 1;
}

#endif
