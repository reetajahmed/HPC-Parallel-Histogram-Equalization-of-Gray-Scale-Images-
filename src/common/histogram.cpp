#include "common/histogram.h"

#include <stdexcept>

namespace phe {

// TODO
Cdf computeCdf(const Histogram&) {
    throw std::logic_error("computeCdf: not implemented");
}

// TODO
std::uint64_t findCdfMin(const Cdf&) {
    throw std::logic_error("findCdfMin: not implemented");
}

}  // namespace phe
