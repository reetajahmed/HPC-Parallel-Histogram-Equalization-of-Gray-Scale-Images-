#include "mpi/mpi.h"

#include <stdexcept>

namespace phe {

// TODO
Image equalizeMpi(const Image&, MPI_Comm, StageTimes&) {
    throw std::logic_error("equalizeMpi: not implemented");
}

}  // namespace phe
