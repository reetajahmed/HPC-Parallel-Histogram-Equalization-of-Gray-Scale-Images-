# Tests

All tests work. A test whose dependency (OpenMP or MPI) was not found exits with code 77, which CTest reports as *Skipped*.

| File | Verifies |
|---|---|
| `test_image_loading.cpp` | Every dataset image loads as one gray channel; save/load round trip; errors on bad files |
| `test_sequential.cpp` | CDF and LUT on the worked example of the project description (scaled to 20); sequential output against an independent reference on synthetic images; brightest pixel becomes 255; intensity order kept; an empty image throws. `test_sequential "Grayscale images"` also checks the dataset |
| `test_openmp.cpp` | OpenMP histogram, LUT and output against an independent reference and the sequential version, at 1-16 threads, on synthetic images (constant, low contrast, odd sizes, 1 x 1, ...); 50 repeated runs to expose races. `test_openmp "Grayscale images"` also checks the dataset |
| `test_mpi.cpp` | MPI output against the reference and the sequential version, run with 1, 2, 3, 4 and 7 processes: pixel counts that do not divide evenly, fewer pixels than processes (1 x 1), and an empty image, which must make every rank throw instead of hanging. `mpiexec -n 4 test_mpi "Grayscale images"` also checks the dataset |
| `test_correctness.cpp` | All three versions give identical pixels: sequential, OpenMP at 1, 2, 3, 4, 8 and 16 threads, and MPI with 4 processes, on the synthetic images and the whole dataset |

`test_helpers.h` holds what the last three share: the check counter, the independent reference (written from `docs/algorithm.md` without the shared helpers) and the synthetic images.

Run with `ctest --test-dir build` (add `-C Release` with Visual Studio; needs CMake 3.20+). CTest starts the MPI tests with `mpiexec` (MS-MPI) or `mpirun`, as found by CMake.
