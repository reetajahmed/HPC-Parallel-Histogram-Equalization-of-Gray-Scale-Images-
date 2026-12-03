# Implementation notes

All three versions are planned; none is implemented yet. They share image I/O, the CDF and LUT declarations, and the timers. Only the histogram and pixel transformation are parallelized.

| | Sequential | OpenMP | MPI |
|---|---|---|---|
| Memory | Single thread | Shared | Distributed |
| Histogram | One loop | Thread-local, then merged | Local per rank, then `MPI_Reduce` |
| CDF and LUT | Serial | Serial | Rank 0, then `MPI_Bcast` |
| Transform | One loop | Parallel loop | Local chunk, then `MPI_Gatherv` |
| Configured by | - | Thread-count argument | `mpirun -np` |

- **MPI:** distribute pixels with `MPI_Scatterv`, as `N` may not divide evenly. Broadcast the dimensions first.
- **MPI timing:** barrier before each timed stage and report the maximum over ranks.
- **OpenMP on MSVC:** the default `/openmp` is OpenMP 2.0, so use signed loop indices and avoid array reductions.
- **Include path:** `include/mpi/mpi.h` shares its name with the system header. Include it as `"mpi/mpi.h"`.
