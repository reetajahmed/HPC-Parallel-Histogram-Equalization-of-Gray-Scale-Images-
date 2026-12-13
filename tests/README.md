# Tests

`test_image_loading` and `test_openmp` work. The other tests are placeholders: they exit with code 77, which CTest reports as *Skipped*.

| File | Verifies (or will verify) |
|---|---|
| `test_image_loading.cpp` | Every dataset image loads as one gray channel; save/load round trip; errors on bad files |
| `test_sequential.cpp` | Sequential implementation |
| `test_openmp.cpp` | OpenMP histogram, LUT and output against an independent reference and the sequential version, at 1-16 threads, on synthetic images (constant, low contrast, odd sizes, 1 x 1, ...); 50 repeated runs to expose races. `test_openmp "Grayscale images"` also checks the dataset |
| `test_mpi.cpp` | MPI implementation, including uneven pixel distributions |
| `test_correctness.cpp` | All three versions produce identical output pixels |

Run with `ctest --test-dir build` (add `-C Release` with Visual Studio; needs CMake 3.20+).
To test an implementation, link its library in `CMakeLists.txt` (`sequential_impl`, `openmp_impl` or `mpi_impl`).
