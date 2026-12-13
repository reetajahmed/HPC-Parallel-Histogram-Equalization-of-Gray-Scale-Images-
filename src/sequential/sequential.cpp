#include "sequential/sequential.h"

#include <cstddef>
#include <cstdint>
#include <stdexcept>

#include "common/equalization.h"
#include "common/histogram.h"

using namespace std;

namespace phe {

// Sequential histogram equalization, in three stages:
//   1. Histogram: count how many pixels have each intensity 0..255.
//   2. CDF + LUT: accumulate the histogram and turn it into a lookup table
//      that maps every old intensity to its new, equalized intensity.
//   3. Transform: replace every pixel with LUT[pixel].
// Each stage is timed separately so it can be compared with OpenMP and MPI.
Image equalizeSequential(const Image& input, StageTimes& times) {
    const size_t totalPixels = input.pixels.size();
    // The LUT divides by the pixel count, so an empty image is an error (the
    // OpenMP and MPI versions throw in the same case).
    if (totalPixels == 0) {
        throw invalid_argument("equalizeSequential: the image has no pixels");
    }
    Timer timer;

    // Stage 1: histogram
    // One pass over all pixels; each pixel value (0..255) is used directly as
    // the index of its bin.
    timer.reset();
    // The per-pixel loops use raw pointers, like the OpenMP and MPI loops (see
    // the transform below for why).
    const unsigned char* in = input.pixels.data();
    Histogram histogram{};  // {} sets all 256 counters to 0
    for (size_t i = 0; i < totalPixels; ++i) {
        ++histogram[in[i]];
    }
    times.histogramMs = timer.elapsedMs();

    // Stage 2: CDF and lookup table 
    // Only 256 values, so this stage is cheap. The shared helpers compute:
    //   CDF(i) = H(0) + ... + H(i)
    //   LUT(i) = floor(CDF(i) * 255 / N)
    timer.reset();
    const Cdf cdf = computeCdf(histogram);
    const Lut lut = buildLut(cdf, static_cast<uint64_t>(totalPixels));
    times.cdfLutMs = timer.elapsedMs();

    // Stage 3: pixel transformation 
    // The output has the same size as the input; every pixel is mapped
    // through the LUT.
    timer.reset();
    Image output;
    output.width = input.width;
    output.height = input.height;
    output.channels = 1;
    output.pixels.resize(totalPixels);
    // Do not go back to output.pixels[i] = lut[input.pixels[i]]: a store
    // through unsigned char may change any memory, including the vectors' own
    // data pointers, so MSVC reloads them on every pixel. That made this loop
    // 12.3 ms instead of 10.0 ms on a 24-million-pixel image, and OpenMP with
    // 1 thread (pointer loop) looked faster than this version. With the same
    // raw-pointer loop body in all versions, speedups measure parallelism only.
    unsigned char* out = output.pixels.data();
    for (size_t i = 0; i < totalPixels; ++i) {
        out[i] = lut[in[i]];
    }
    times.transformMs = timer.elapsedMs();

    return output;
}

}  
