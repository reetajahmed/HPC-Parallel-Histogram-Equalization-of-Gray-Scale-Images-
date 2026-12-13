#include <omp.h>

#include <cstdlib>
#include <exception>
#include <iostream>
#include <string>

#include "common/image_io.h"
#include "common/timer.h"
#include "openmp/openmp.h"

using namespace std;
using namespace phe;

namespace {

// Returns the file name without folder and extension:
// "Grayscale images/cat.jpeg" -> "cat"
// (Same helper as in src/sequential/main.cpp, so both name outputs alike.)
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

// Usage: openmp <image> [threads]
// Without [threads], the OpenMP default is used: OMP_NUM_THREADS if it is
// set, otherwise one thread per logical core.
// Run from the project root, so that output/openmp/ exists.
int main(int argc, char** argv) {
    if (argc < 2 || argc > 3) {
        cerr << "Usage: " << argv[0] << " <image> [threads]\n";
        return 1;
    }
    const int requested = argc == 3 ? atoi(argv[2]) : omp_get_max_threads();
    if (requested < 1) {
        cerr << "threads must be a positive integer\n";
        return 1;
    }
    const string inputPath = argv[1];
    // PNG is lossless, so the saved pixels are exactly the equalized ones.
    const string outputPath = "output/openmp/" + fileStem(inputPath) + "_equalized.png";

    try {
        StageTimes times;
        Timer total;  // measures the whole run, including I/O
        Timer stage;

        // 1. Load the image as 8-bit grayscale.
        stage.reset();
        const Image input = loadImage(inputPath);
        times.loadMs = stage.elapsedMs();

        // Small images use fewer threads than requested (openmpThreadCount).
        const int used = openmpThreadCount(input.pixels.size(), requested);

        // The first parallel region of a program creates the OS threads;
        // later regions reuse them. Create them here, outside the timed
        // stages, so the stage times measure the algorithm only (as MPI does
        // not time MPI_Init). Not part of Load: the image is already loaded.
#pragma omp parallel num_threads(used)
        {
        }

        // 2. Equalize (fills histogramMs, cdfLutMs and transformMs).
        const Image output = equalizeOpenMP(input, requested, times);

        // 3. Save the result.
        stage.reset();
        saveImage(outputPath, output);
        times.saveMs = stage.elapsedMs();

        times.totalMs = total.elapsedMs();

        // Report the image size and the time spent in each stage, in the
        // same format as the sequential version, plus the thread count.
        cout << "Image:      " << inputPath << " (" << input.width << " x "
             << input.height << ", " << input.pixels.size() << " pixels)\n"
             << "Output:     " << outputPath << "\n"
             << "Threads:    " << used;
        if (used != requested) {
            cout << " (" << requested << " requested; image too small for more)";
        }
        cout << "\n"
             << "Load:       " << times.loadMs << " ms\n"
             << "Histogram:  " << times.histogramMs << " ms\n"
             << "CDF + LUT:  " << times.cdfLutMs << " ms\n"
             << "Transform:  " << times.transformMs << " ms\n"
             << "Save:       " << times.saveMs << " ms\n"
             << "Total:      " << times.totalMs << " ms\n";
    } catch (const exception& e) {
        cerr << "Error: " << e.what() << "\n";
        return 2;
    }
    return 0;
}
