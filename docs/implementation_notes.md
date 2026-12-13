# Implementation notes

All three versions are implemented. They share image I/O, the CDF and LUT declarations, and the timers. Only the histogram and pixel transformation are parallelized.

| | Sequential | OpenMP | MPI |
|---|---|---|---|
| Memory | Single thread | Shared | Distributed |
| Distribution | - | - | Rank 0 loads, then `MPI_Scatterv` |
| Histogram | One loop | Thread-local, then merged | Local per rank, then `MPI_Allreduce` |
| CDF and LUT | Serial | CDF serial (prefix sum), LUT parallel loop | Every rank, from the same histogram |
| Transform | One loop | Parallel loop | Local block, then `MPI_Gatherv` to rank 0 |
| Configured by | - | Thread-count argument, else `OMP_NUM_THREADS` | `mpiexec -n` / `mpirun -np` |

- **MPI distribution:** `N` is the number of pixels and `p` the number of processes. Rank 0 broadcasts the width and height, then distributes the pixels with `MPI_Scatterv`, as `N` may not divide evenly: every rank gets `N / p` pixels and the first `N % p` ranks get one more. `MPI_Gatherv` uses the same counts and displacements to put the equalized blocks back in order.
- **Why `MPI_Allreduce`:** it sums the local histograms and gives the result to every rank in one collective call, instead of two (`MPI_Reduce` + `MPI_Bcast` of the LUT). Every rank needs the LUT for its own pixels, and recomputing the 256 entries on each rank is negligible. The histogram is exact integer counts, so every rank builds the same LUT as the sequential version.
- **MPI timing:** each timed stage starts with `MPI_Barrier`, so waiting left over from the previous stage is not counted in it, and the time reported is the maximum over ranks (`MPI_Reduce` with `MPI_MAX`). Load, save and total are measured on rank 0. Two extra `StageTimes` fields hold the communication: `scatterMs` (dimension broadcast + `MPI_Scatterv`) and `gatherMs` (output allocation on rank 0 + `MPI_Gatherv`); they stay 0 in the other versions. The histogram time includes the `MPI_Allreduce` of the 256 counts.
- **Comparing versions:** the processing time of MPI is scatter + histogram + CDF/LUT + transform + gather, which is the fair figure to compare with histogram + CDF/LUT + transform of the other versions (scatter and gather count as 0 there). Histogram + CDF/LUT + transform alone shows the computing part only.
- **MPI limit:** `MPI_Scatterv` counts are `int`, so an image must have 1 to `INT_MAX` pixels (about 2.1 billion).
- **OpenMP histogram:** one private 256-bin row per thread in a buffer allocated before the parallel region, each row padded by a cache line (no false sharing). After the implicit barrier of the counting loop, the rows are merged in parallel by bin: each thread sums whole columns, so no locks or atomics are needed.
- **OpenMP small images:** at most one thread per 32768 pixels (`kMinPixelsPerThread`); the program reports the count actually used.
- **OpenMP timing:** the program starts the thread team before the timed stages, so thread creation is not counted (like `MPI_Init`).
- **OpenMP on MSVC:** the default `/openmp` is OpenMP 2.0, so use signed loop indices and avoid array reductions.
- **Include path:** `include/mpi/mpi.h` shares its name with the system header. Include it as `"mpi/mpi.h"`.
