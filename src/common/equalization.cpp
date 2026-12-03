#include "common/equalization.h"

#include <stdexcept>

namespace phe {

// TODO
Lut buildLut(const Cdf&, std::uint64_t, unsigned char) {
    throw std::logic_error("buildLut: not implemented");
}

}  // namespace phe
