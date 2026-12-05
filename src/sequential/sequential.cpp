#include "sequential/sequential.h"

#include <cstddef>
#include <cstdint>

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
    Timer timer;

    // Stage 1: histogram
    // One pass over all pixels; each pixel value (0..255) is used directly as
    // the index of its bin.
    timer.reset();
    Histogram histogram{};  // {} sets all 256 counters to 0
    for (size_t i = 0; i < totalPixels; ++i) {
        ++histogram[input.pixels[i]];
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
    for (size_t i = 0; i < totalPixels; ++i) {
        output.pixels[i] = lut[input.pixels[i]];
    }
    times.transformMs = timer.elapsedMs();

    return output;
}

}  
