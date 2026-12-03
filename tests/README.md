# Tests

`test_image_loading` works. The other tests are placeholders: they exit with code 77, which CTest reports as *Skipped*.

| File | Verifies (or will verify) |
|---|---|
| `test_image_loading.cpp` | Every dataset image loads as one gray channel; save/load round trip; errors on bad files |
| `test_sequential.cpp` | Sequential implementation |
| `test_openmp.cpp` | OpenMP implementation at several thread counts |
| `test_mpi.cpp` | MPI implementation, including uneven pixel distributions |
| `test_correctness.cpp` | All three versions produce identical output pixels |

Run with `ctest --test-dir build` (add `-C Release` with Visual Studio; needs CMake 3.20+).
To test an implementation, link its library in `CMakeLists.txt` (`sequential_impl`, `openmp_impl` or `mpi_impl`).
