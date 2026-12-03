# Parallel Histogram Equalization of Grayscale Images

A university High Performance Computing project comparing three C++17 implementations of histogram equalization: **Sequential**, **OpenMP** and **MPI**.

Histogram equalization improves contrast by remapping intensities through the image's cumulative histogram. See [docs/algorithm.md](docs/algorithm.md).

**Status:** image loading and saving work. The algorithms are not implemented yet.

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

The programs accept these arguments already, but report "not implemented" (exit code 3).

```bash
./build/sequential "Grayscale images/image.jpg"
./build/openmp "Grayscale images/image.jpg" 4
mpirun -np 4 ./build/mpi "Grayscale images/image.jpg"
```

With Visual Studio the executables are in `build\Release\`, and MPI is started with `mpiexec -n 4`.

## Layout

The dataset is in `Grayscale images/`. See [docs/project_structure.md](docs/project_structure.md) for the rest.

## Development stages

- [x] Project structure and build system
- [ ] Final dataset and inventory
- [x] Image I/O
- [ ] Sequential, OpenMP and MPI implementations
- [ ] Correctness tests
- [ ] Benchmarks and analysis
