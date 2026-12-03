#include "common/equalization.h"

namespace phe {

Lut buildLut(const Cdf& cdf, std::uint64_t totalPixels, unsigned char maxValue) {
    Lut lut{};
    for (std::size_t i = 0; i < kBins; ++i) {
        // Integer division rounds down (floor).
        lut[i] = static_cast<unsigned char>(cdf[i] * maxValue / totalPixels);
    }
    return lut;
}

}  // namespace phe
