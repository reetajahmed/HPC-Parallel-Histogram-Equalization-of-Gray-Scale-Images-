#include "common/equalization.h"

#include <stdexcept>

namespace phe {

// TODO
Lut buildLut(const Cdf&, std::uint64_t, std::uint64_t) {
    throw std::logic_error("buildLut: not implemented");
}

}  // namespace phe
