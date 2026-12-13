#include <exception>
#include <iostream>
#include <string>

#include "common/image_io.h"
#include "common/timer.h"
#include "mpi/mpi.h"

using namespace std;
using namespace phe;

namespace {

// Returns the file name without folder and extension:
// "Grayscale images/cat.jpeg" -> "cat"
string fileStem(const string& path) {
    const size_t slash = path.find_last_of("/\\");
    string name = (slash == string::npos) ? path : path.substr(slash + 1);
    const size_t dot = name.find_last_of('.');
    if (dot != string::npos && dot > 0) {
        name = name.substr(0, dot);
    }
    return name;
}

}

// Usage: mpiexec -n <processes> mpi <image>
// Run from the project root, so that output/mpi/ exists.
// Rank 0 loads and saves the image; all ranks share the equalization.
int main(int argc, char** argv) {
    MPI_Init(&argc, &argv);
    int rank = 0;
    int size = 1;
    MPI_Comm_rank(MPI_COMM_WORLD, &rank);
    MPI_Comm_size(MPI_COMM_WORLD, &size);

    if (argc != 2) {
        if (rank == 0) {
            cerr << "Usage: mpiexec -n <processes> " << argv[0] << " <image>\n";
        }
        MPI_Finalize();
        return 1;
    }
    const string inputPath = argv[1];
    // PNG is lossless, so the saved pixels are exactly the equalized ones.
    const string outputPath = "output/mpi/" + fileStem(inputPath) + "_equalized.png";

    StageTimes times;
    Timer total;  // measures the whole run on rank 0, including I/O
    Timer stage;

    // 1. Load the image as 8-bit grayscale (rank 0 only).
    // If loading fails, input stays empty (0 x 0). Rank 0 then broadcasts
    // 0 x 0 inside equalizeMpi, and every rank stops there together.
    Image input;
    bool loaded = true;
    if (rank == 0) {
        try {
            stage.reset();
            input = loadImage(inputPath);
            times.loadMs = stage.elapsedMs();
        } catch (const exception& e) {
            cerr << "Error: " << e.what() << "\n";
            loaded = false;
        }
    }

    // 2. Equalize on all ranks (fills scatterMs, histogramMs, cdfLutMs,
    //    transformMs and gatherMs on rank 0).
    Image output;
    try {
        output = equalizeMpi(input, MPI_COMM_WORLD, times);
    } catch (const exception& e) {
        // Thrown on every rank at the same point, so no rank is left waiting.
        if (rank == 0 && loaded) {
            cerr << "Error: " << e.what() << "\n";
        }
        MPI_Finalize();
        return 2;
    }

    // 3. Save the result and report (rank 0 only). There is no MPI call after
    //    this point, so an error here only concerns rank 0.
    int status = 0;
    if (rank == 0) {
        try {
            stage.reset();
            saveImage(outputPath, output);
            times.saveMs = stage.elapsedMs();

            times.totalMs = total.elapsedMs();

            // Same lines as the sequential version, in the same order, plus
            // the process count and the two communication stages.
            cout << "Image:      " << inputPath << " (" << input.width << " x "
                 << input.height << ", " << input.pixels.size() << " pixels)\n"
                 << "Output:     " << outputPath << "\n"
                 << "Processes:  " << size << "\n"
                 << "Load:       " << times.loadMs << " ms\n"
                 << "Scatter:    " << times.scatterMs << " ms\n"
                 << "Histogram:  " << times.histogramMs << " ms\n"
                 << "CDF + LUT:  " << times.cdfLutMs << " ms\n"
                 << "Transform:  " << times.transformMs << " ms\n"
                 << "Gather:     " << times.gatherMs << " ms\n"
                 << "Save:       " << times.saveMs << " ms\n"
                 << "Total:      " << times.totalMs << " ms\n";
        } catch (const exception& e) {
            cerr << "Error: " << e.what() << "\n";
            status = 2;
        }
    }

    MPI_Finalize();
    return status;
}
