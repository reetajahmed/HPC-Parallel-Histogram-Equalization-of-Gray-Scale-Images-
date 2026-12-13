#include <exception>
#include <iostream>
#include <string>

#include "common/image_io.h"
#include "common/timer.h"
#include "sequential/sequential.h"

using namespace std;
using namespace phe;

/*
1. Receiving the image path.
2. Loading the image.
3. Calling the Sequential implementation.
4. Saving the equalized image.
5. Measuring and printing execution times.
6. Handling errors.*/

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

// Usage: sequential <image>
// Run from the project root, so that output/sequential/ exists.
int main(int argc, char** argv) {
    if (argc != 2) {
        cerr << "Usage: " << argv[0] << " <image>\n";
        return 1;
    }
    const string inputPath = argv[1];
    // PNG is lossless, so the saved pixels are exactly the equalized ones.
    const string outputPath = "output/sequential/" + fileStem(inputPath) + "_equalized.png";

    try {
        StageTimes times;
        Timer total;  // measures the whole run, including I/O
        Timer stage;

        // 1. Load the image as 8-bit grayscale.
        stage.reset();
        const Image input = loadImage(inputPath);
        times.loadMs = stage.elapsedMs();

        // 2. Equalize (fills histogramMs, cdfLutMs and transformMs).
        const Image output = equalizeSequential(input, times);

        // 3. Save the result.
        stage.reset();
        saveImage(outputPath, output);
        times.saveMs = stage.elapsedMs();

        times.totalMs = total.elapsedMs();

        // Report the image size and the time spent in each stage.
        cout << "Image:      " << inputPath << " (" << input.width << " x "
             << input.height << ", " << input.pixels.size() << " pixels)\n"
             << "Output:     " << outputPath << "\n"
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
