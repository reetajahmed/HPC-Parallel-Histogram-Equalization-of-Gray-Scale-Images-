#pragma once

#include <array>
#include <cstdint>

#include "common/histogram.h"

namespace phe {

using Lut = std::array<unsigned char, kBins>;

// LUT(i) = floor(CDF(i) / N * maxValue), as in the project description.
// Use 64-bit integer arithmetic: (CDF(i) * maxValue) / N. Integer division
// floors exactly. N must be greater than 0.
// maxValue is 255 for real images; the worked example in the PDF uses 20.
Lut buildLut(const Cdf& cdf, std::uint64_t totalPixels, unsigned char maxValue = 255);

}  // namespace phe
