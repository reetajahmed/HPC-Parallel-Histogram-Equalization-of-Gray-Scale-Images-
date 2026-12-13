#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

#include "common/equalization.h"
#include "common/histogram.h"
#include "common/image_io.h"
#include "common/timer.h"

namespace phe {

// Fills the histogram, CDF/LUT and transform fields of `times`.
// `threads` is an upper bound; see openmpThreadCount().
Image equalizeOpenMP(const Image& input, int threads, StageTimes& times);

// Smallest number of pixels worth giving to one thread. Below this, starting
// and synchronizing a thread costs more than the work it would do.
constexpr std::size_t kMinPixelsPerThread = 32768;

// Threads equalizeOpenMP() uses for an image of `pixels` pixels: `requested`,
// reduced so that every thread gets at least kMinPixelsPerThread pixels, and
// never less than 1.
int openmpThreadCount(std::size_t pixels, int requested);

// The two parallel stages, exposed so the tests can check them on their own.
// Unlike equalizeOpenMP(), they use exactly `threads` threads (at least 1).

// Histogram computed with one private histogram per thread, then merged.
Histogram histogramOpenMP(const std::vector<unsigned char>& pixels, int threads);

// Same values as buildLut(cdf, totalPixels), one bin per loop iteration.
Lut lutOpenMP(const Cdf& cdf, std::uint64_t totalPixels, int threads);

}  // namespace phe
