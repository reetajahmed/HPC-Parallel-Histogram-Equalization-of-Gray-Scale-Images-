# Performance analysis

All numbers come from one benchmark session (`scripts/run_benchmarks.py`, then `scripts/analyze_results.py`). The full table is [results/processed/summary.md](../results/processed/summary.md) and the graphs are in [results/graphs/](../results/graphs/).

## Environment

| | |
|---|---|
| CPU | Intel Core i7-13650HX: 14 cores (6 performance + 8 efficiency), 20 logical CPUs |
| RAM | 24 GB |
| OS | Windows 11 |
| Compiler | MSVC 19.44 (Visual Studio 2022), Release: `/O2 /Ob2 /DNDEBUG`, OpenMP 2.0 (`/openmp`) |
| MPI | Microsoft MPI 10.0, all processes on this one machine |

## Method

- **Images:** all 61 dataset images, 50 thousand to 48 million pixels, 1.09 billion pixels in total ([dataset_info.md](dataset_info.md)).
- **Counts:** sequential, OpenMP with 1, 2, 4, 8 and 16 threads, MPI with 1, 2, 4, 8 and 16 processes.
- **Runs:** each configuration runs 5 times per image, every run as a new process, exactly as a user runs the program. The runs are interleaved in a shuffled order, so drift of the machine during the hour-long session does not favour any version.
- **Statistic:** the median of the 5 runs per image, summed over the 61 images (so the large images weigh the most). The spread is given as the fastest and slowest of the 5 passes.
- **Processing time** = scatter + histogram + CDF/LUT + transform + gather, without file I/O. Scatter and gather are MPI's communication (0 for the other versions). This is the figure compared between versions ([implementation_notes.md](implementation_notes.md), "Comparing versions").
- **Total time** = from before loading to after saving the image.
- **Speedup** `S(p) = T_sequential / T(p)`, **efficiency** `E(p) = S(p) / p`, with `p` the threads or processes requested.
- **Correctness:** every version gives pixels identical to the sequential version on the whole dataset (`test_correctness`).

## Execution times

Processing time in ms, sum over the 61 images:

| Version | p | Scatter | Histogram | CDF + LUT | Transform | Gather | Processing | Fastest-slowest pass |
|---|---|---|---|---|---|---|---|---|
| Sequential | 1 | - | 753.9 | 0.12 | 735.2 | - | **1502.6** | 1410-1632 |
| OpenMP | 1 | - | 706.5 | 0.10 | 703.8 | - | 1424.6 | 1391-1543 |
| OpenMP | 2 | - | 436.4 | 0.13 | 516.4 | - | 961.1 | 930-986 |
| OpenMP | 4 | - | 263.4 | 0.23 | 398.7 | - | 663.4 | 637-687 |
| OpenMP | 8 | - | 184.1 | 0.34 | 368.1 | - | 556.1 | 564-617 |
| OpenMP | 16 | - | 134.9 | 0.82 | 362.2 | - | **502.3** | 498-561 |
| MPI | 1 | 404.0 | 751.0 | 0.09 | 771.2 | 413.8 | 2374.6 | 2234-2528 |
| MPI | 2 | 358.0 | 480.6 | 0.12 | 460.0 | 486.1 | 1808.8 | 1667-1850 |
| MPI | 4 | 353.7 | 287.5 | 0.14 | 255.2 | 529.2 | 1445.7 | 1431-1500 |
| MPI | 8 | 410.1 | 231.3 | 0.13 | 166.8 | 543.4 | **1367.9** | 1339-1445 |
| MPI | 16 | 580.1 | 221.6 | 0.13 | 121.3 | 823.7 | 1785.4 | 1753-1842 |

Whole program, sum over the 61 images: load about 10.2 s, save 74-78 s, total 85.6-90.0 s for every version.

## Speedup and efficiency

Processing time:

| p | OpenMP S | OpenMP E | MPI S | MPI E |
|---|---|---|---|---|
| 1 | 1.05 | 1.05 | 0.63 | 0.63 |
| 2 | 1.56 | 0.78 | 0.83 | 0.42 |
| 4 | 2.26 | 0.57 | 1.04 | 0.26 |
| 8 | 2.70 | 0.34 | 1.10 | 0.14 |
| 16 | 2.99 | 0.19 | 0.84 | 0.05 |

![Speedup](../results/graphs/speedup.png)
![Efficiency](../results/graphs/efficiency.png)
![Processing time by stage](../results/graphs/stage_breakdown.png)
![Whole program time](../results/graphs/total_time.png)

Whole program: the speedup is 0.95 to 1.00 for every configuration.

## Discussion

- **The algorithm does very little work per pixel:** one counter increment for the histogram and one table lookup for the transform, about 1.4 ns per pixel sequentially. Such a loop is limited by memory traffic more than by computation, which caps the speedup of any parallel version.
- **OpenMP is the fastest version: 3.0 times faster than sequential with 16 threads.**
  - The histogram scales well: 5.6 times faster at 16 threads. Each thread counts its own block into a private histogram, and the merge is only 256 bins.
  - The transform scales only 2 times. Its stage time includes allocating and zero-filling the full output image, which one thread does before the parallel loop. That serial part, plus the memory bandwidth shared by all cores, limits it (Amdahl's law).
  - Beyond 8 threads the gain is small. The CPU has 6 performance cores and 8 slower efficiency cores; with `schedule(static)` every thread gets the same number of pixels, so threads on efficiency cores likely finish last and the others wait for them.
  - With 1 thread, OpenMP and sequential take the same time: 1.05 is within the spread of the sequential runs (1410-1632 ms).
- **MPI is at best 1.10 times faster (8 processes), and slower than sequential with 1, 2 and 16 processes.**
  - The computation itself scales: histogram + transform drops from 1522 ms (1 process) to 343 ms (16 processes), 4.4 times.
  - But every pixel is first sent to the processes (`MPI_Scatterv`) and the result collected back (`MPI_Gatherv`). On one machine this copies the whole image in each direction: 0.8 to 1.4 s in total, about as much as the whole sequential computation, because copying a byte costs about as much as processing it here.
  - With 1 process, MPI still copies the image twice, so it is slower than sequential (0.63).
  - With 16 processes there are more processes than physical cores (14), and the gather grows to 824 ms, so the time goes up again.
  - MPI suits problems where the data is already spread over several machines, or where each element needs much more computation. For an image in the memory of one machine, shared memory (OpenMP) avoids the copies.
- **For the whole program, no version is faster.** Loading (decoding JPEG, about 12%) and saving (encoding PNG, about 86%) take almost all the time and are sequential in every version; processing is under 2% of the total. By Amdahl's law, the whole-program speedup cannot exceed about 1.02 even with unlimited processors.
- **CDF + LUT** takes about 0.1 ms in total: 256 values, whatever the image size, so parallelizing it does not matter. OpenMP's parallel LUT gets slightly slower with more threads, from the cost of starting the parallel loop.

## Conclusion

On one multi-core machine, OpenMP gives the best speedup for histogram equalization (3.0 times on the processing, at 16 threads), because the threads share the image and nothing has to be copied. MPI computes faster with more processes, but sending and collecting the pixels costs about as much as the computation saves, so its best speedup is 1.10. For the complete program, reading and writing the image files dominate, so all three versions take about the same time.
