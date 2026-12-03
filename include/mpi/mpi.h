#pragma once

// Shares its name with the system MPI header. Include this file only as
// "mpi/mpi.h" and never add include/mpi to the include path.
#include <mpi.h>

#include "common/image_io.h"
#include "common/timer.h"

namespace phe {

// Collective over `comm`. `input` is read on rank 0 only, and the result is
// valid on rank 0 only.
Image equalizeMpi(const Image& input, MPI_Comm comm, StageTimes& times);

}  // namespace phe
