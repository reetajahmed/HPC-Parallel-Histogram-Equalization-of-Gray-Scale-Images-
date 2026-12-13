# Parallel Histogram Equalization of Grayscale Images

A university High Performance Computing project comparing three C++17 implementations of histogram equalization: **Sequential**, **OpenMP** and **MPI**.

Histogram equalization improves contrast by remapping intensities through the image's cumulative histogram. See [docs/algorithm.md](docs/algorithm.md).

**Status:** image I/O and the sequential, OpenMP and MPI versions work.

## Objectives

- Implement the same algorithm in three versions with identical output pixels.
- Measure and compare execution time, speedup and efficiency.

## Requirements

- C++17 compiler (GCC 8+ or MSVC 2019+) and CMake 3.14+
- OpenMP for `openmp`; an MPI implementation for `mpi` (Open MPI or MPICH on Linux, MS-MPI on Windows)
- Image I/O: stb, included in `libraries/stb/` and used only to read and write images. Nothing to install.

On Ubuntu: `sudo apt install build-essential cmake libopenmpi-dev openmpi-bin`

## Build

```bash
cmake -S . -B build
cmake --build build --config Release
```

Build one version with `--target sequential`, `--target openmp` or `--target mpi`. A version whose dependency is missing is skipped with a warning.

## Run

Run from the project root: outputs are written to `output/<version>/<image>_equalized.png`.

```bash
./build/sequential "Grayscale images/image.jpg"
./build/openmp "Grayscale images/image.jpg" 4
mpirun -np 4 ./build/mpi "Grayscale images/image.jpg"
```

With Visual Studio the executables are in `build\Release\`, and MPI is started with `mpiexec -n 4`.

The OpenMP thread count is the optional argument; without it, OpenMP's default is used (`OMP_NUM_THREADS` if set, otherwise one per logical core):

```bash
OMP_NUM_THREADS=4 ./build/openmp "Grayscale images/image.jpg"
```

## Tests

```bash
ctest --test-dir build -C Release --output-on-failure
```

The tests check every version against an independent reference and that all three give identical pixels on the whole dataset. See [tests/README.md](tests/README.md).

## Benchmark

One method for all three versions, in one session on one machine: every dataset image, each run 5 times as a new process, the same thread and process counts (1, 2, 4, 8, 16), and the median per image. The runs are interleaved in a shuffled order, so drift of the machine during the hour-long run does not favour any version. Requires Python 3; the graphs also need `pip install matplotlib`.

```bash
python scripts/run_benchmarks.py      # writes results/raw/<version>/
python scripts/analyze_results.py     # writes results/processed/ and results/graphs/
```

`python scripts/run_benchmarks.py --help` lists the options (runs, counts, versions, MPI launcher). The results and the analysis are in [results/README.md](results/README.md) and [docs/performance_analysis.md](docs/performance_analysis.md).

`benchmark_openmp` is a quick in-process comparison of sequential and OpenMP only (no I/O, same loaded image). The report uses the scripts above, not this tool:

```bash
./build/benchmark_openmp "Grayscale images" 7 results/raw/openmp_benchmark.csv
```

## Layout

The dataset is in `Grayscale images/`. See [docs/project_structure.md](docs/project_structure.md) for the rest.

## Development stages

- [x] Project structure and build system
- [x] Final dataset and inventory ([docs/dataset_info.md](docs/dataset_info.md))
- [x] Image I/O
- [x] Sequential and OpenMP implementations
- [x] MPI implementation
- [x] Correctness tests
- [x] Benchmarks and analysis
- [ ] Report
