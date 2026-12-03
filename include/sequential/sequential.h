#pragma once

#include "common/image_io.h"
#include "common/timer.h"

namespace phe {

// Fills the histogram, CDF/LUT and transform fields of `times`.
Image equalizeSequential(const Image& input, StageTimes& times);

}  // namespace phe
