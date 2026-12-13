# Project structure

| Path | Purpose |
|---|---|
| `Grayscale images/` | Input dataset; do not modify |
| `include/common/`, `src/common/` | Shared image I/O, CDF and LUT, timers |
| `include/<version>/`, `src/<version>/` | One implementation: `sequential`, `openmp` or `mpi` |
| `src/<version>/main.cpp` | Entry point, kept separate so tests can link the implementation |
| `libraries/` | External image I/O library (stb) |
| `tests/` | CTest programs (`test_helpers.h`: shared reference and test images) |
| `output/<version>/` | Generated images (not in Git) |
| `results/raw/<version>/` | Benchmark times, every run (`run_benchmarks.py`) |
| `results/processed/`, `results/graphs/` | Medians, speedup, efficiency and graphs (`analyze_results.py`) |
| `scripts/` | `run_benchmarks.py` (runs all versions) and `analyze_results.py` (tables and graphs) |
| `docs/` | Documentation, dataset inventory, project description (PDF) |
