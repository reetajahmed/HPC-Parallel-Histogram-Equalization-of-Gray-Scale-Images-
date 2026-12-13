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
- **Comparing versions:** the processing time is scatter + histogram + CDF/LUT + transform + gather (no file I/O; scatter and gather are 0 for sequential and OpenMP). It is the fair figure to compare the versions. The single stages are not: sequential and OpenMP allocate the full output inside Transform, while MPI allocates small per-rank blocks in Transform and the full output in Gather. Total (load to save) is mostly PNG saving, so it hardly depends on the version; MPI's total is measured on rank 0 and does not include starting MPI.
- **Threads and processes (p):** speedup and efficiency use the requested p. OpenMP uses at most one thread per 32768 pixels (below), so it uses fewer threads on `cat.jpeg`; MPI always uses all p processes.
- **MPI limit:** `MPI_Scatterv` counts are `int`, so an image must have 1 to `INT_MAX` pixels (about 2.1 billion).
- **OpenMP histogram:** one private 256-bin row per thread in a buffer allocated before the parallel region, each row padded by a cache line (no false sharing). After the implicit barrier of the counting loop, the rows are merged in parallel by bin: each thread sums whole columns, so no locks or atomics are needed.
- **OpenMP small images:** at most one thread per 32768 pixels (`kMinPixelsPerThread`); the program reports the count actually used.
- **OpenMP timing:** the program starts the thread team before the timed stages, so thread creation is not counted (like `MPI_Init`).
- **Same per-pixel code in every version:** the histogram and transform loops index raw pointers (`pixels.data()`), not `vector[i]`. With `vector[i]`, MSVC reloaded the vectors' data pointers on every pixel of the transform (a store through `unsigned char` may change any memory, including those pointers): the sequential transform took 12.3 ms instead of 10.0 ms on a 24-million-pixel image, which made OpenMP with 1 thread look 1.1 to 1.6 times faster than sequential. With the same loop code, the two take the same time, so speedups measure parallelism only.
- **Empty images:** all three versions throw `std::invalid_argument` or `std::runtime_error` for an image with no pixels (the LUT divides by the pixel count). In MPI every rank throws, so no rank waits in a collective call.
- **OpenMP on MSVC:** the default `/openmp` is OpenMP 2.0, so use signed loop indices and avoid array reductions.
- **Include path:** `include/mpi/mpi.h` shares its name with the system header. Include it as `"mpi/mpi.h"`.
