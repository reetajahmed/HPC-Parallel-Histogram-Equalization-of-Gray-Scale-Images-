#include "common/histogram.h"

namespace phe {

Cdf computeCdf(const Histogram& histogram) {
    Cdf cdf{};
    std::uint64_t sum = 0;
    for (std::size_t i = 0; i < kBins; ++i) {
        sum += histogram[i];
        cdf[i] = sum;
    }
    return cdf;
}

}  // namespace phe
