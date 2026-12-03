#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

namespace phe {

constexpr std::size_t kBins = 256;

// 64-bit counts; the matching MPI datatype is MPI_UINT64_T.
using Histogram = std::array<std::uint64_t, kBins>;
using Cdf = std::array<std::uint64_t, kBins>;

// CDF(i) = H(0) + ... + H(i)
Cdf computeCdf(const Histogram& histogram);

// First nonzero CDF value.
std::uint64_t findCdfMin(const Cdf& cdf);

}  // namespace phe
