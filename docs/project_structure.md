# Project structure

| Path | Purpose |
|---|---|
| `Grayscale images/` | Input dataset; do not modify |
| `include/common/`, `src/common/` | Shared image I/O, CDF and LUT, timers |
| `include/<version>/`, `src/<version>/` | One implementation: `sequential`, `openmp` or `mpi` |
| `src/<version>/main.cpp` | Entry point, kept separate so tests can link the implementation |
| `libraries/` | External image I/O library (not added yet) |
| `tests/` | CTest programs |
| `output/<version>/` | Generated images (not in Git) |
| `results/` | Benchmark data and graphs |
| `scripts/` | Benchmark script |
| `docs/` | Documentation |
