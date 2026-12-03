# Tests

All tests are placeholders: they exit with code 77, which CTest reports as *Skipped*.

| File | Will verify |
|---|---|
| `test_image_loading.cpp` | Loading, one-channel buffers, errors on bad files |
| `test_sequential.cpp` | Sequential implementation |
| `test_openmp.cpp` | OpenMP implementation at several thread counts |
| `test_mpi.cpp` | MPI implementation, including uneven pixel distributions |
| `test_correctness.cpp` | All three versions produce identical output pixels |

Run with `ctest --test-dir build` (add `-C Release` with Visual Studio; needs CMake 3.20+).
To test an implementation, link its library in `CMakeLists.txt` (`sequential_impl`, `openmp_impl` or `mpi_impl`).
