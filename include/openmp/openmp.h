#pragma once

#include "common/image_io.h"
#include "common/timer.h"

namespace phe {

// Fills the histogram, CDF/LUT and transform fields of `times`.
Image equalizeOpenMP(const Image& input, int threads, StageTimes& times);

}  // namespace phe
