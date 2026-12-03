#pragma once

#include <array>
#include <cstdint>

#include "common/histogram.h"

namespace phe {

using Lut = std::array<unsigned char, kBins>;

// Conventions shared by all three implementations (see docs/algorithm.md):
//  - LUT(i) = round((CDF(i) - CDF_min) / (N - CDF_min) * 255), halves round up.
//    In integers, with d = N - CDF_min: (2*255*(CDF(i) - CDF_min) + d) / (2*d)
//  - CDF(i) < CDF_min (bins below the first used one): LUT(i) = 0. Check this
//    before subtracting, because the counts are unsigned.
//  - Constant image (N == CDF_min): identity LUT, LUT(i) = i.
Lut buildLut(const Cdf& cdf, std::uint64_t cdfMin, std::uint64_t totalPixels);

}  // namespace phe
