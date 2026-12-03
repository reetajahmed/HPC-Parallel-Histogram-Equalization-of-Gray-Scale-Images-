#include <iostream>

#include "mpi/mpi.h"

int main(int argc, char** argv) {
    MPI_Init(&argc, &argv);
    int rank = 0;
    int size = 1;
    MPI_Comm_rank(MPI_COMM_WORLD, &rank);
    MPI_Comm_size(MPI_COMM_WORLD, &size);

    int status = 3;
    if (argc != 2) {
        if (rank == 0) std::cerr << "Usage: " << argv[0] << " <image>\n";
        status = 1;
    } else if (rank == 0) {
        // TODO: load on rank 0, equalizeMpi, save to output/mpi/
        std::cerr << "mpi (" << size << " processes): not implemented yet\n";
    }
    MPI_Finalize();
    return status;
}
