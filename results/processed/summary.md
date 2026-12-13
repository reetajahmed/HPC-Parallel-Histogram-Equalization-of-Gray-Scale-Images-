# Benchmark summary

61 images, 5 runs each; every value is a sum over the images of the per-image medians, in ms. Machine: Intel64 Family 6 Model 183 Stepping 1, GenuineIntel, 20 logical CPUs. Session: 2026-12-14T00:06:35.

Processing = scatter + histogram + CDF/LUT + transform + gather (no file I/O); min-max = fastest and slowest pass. The single stages are not comparable across versions (see docs/implementation_notes.md), only Processing. Total includes loading and saving the image. S = T_sequential / T, E = S / p; p = threads/processes requested, min used = fewest threads OpenMP used on an image.

| Version | p | min used | Scatter | Histogram | CDF+LUT | Transform | Gather | Processing | min-max | S (processing) | E (processing) | Load | Save | Total | S (total) |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| sequential | 1 | 1 | 0.0 | 753.9 | 0.12 | 735.2 | 0.0 | 1502.6 | 1410-1632 | 1.00 | 1.00 | 10150 | 74193 | 85923 | 1.00 |
| openmp | 1 | 1 | 0.0 | 706.5 | 0.10 | 703.8 | 0.0 | 1424.6 | 1391-1543 | 1.05 | 1.05 | 10152 | 73870 | 85589 | 1.00 |
| openmp | 2 | 1 | 0.0 | 436.4 | 0.13 | 516.4 | 0.0 | 961.1 | 930-986 | 1.56 | 0.78 | 10257 | 74144 | 85656 | 1.00 |
| openmp | 4 | 1 | 0.0 | 263.4 | 0.23 | 398.7 | 0.0 | 663.4 | 637-687 | 2.26 | 0.57 | 10411 | 75348 | 86571 | 0.99 |
| openmp | 8 | 1 | 0.0 | 184.1 | 0.34 | 368.1 | 0.0 | 556.1 | 564-617 | 2.70 | 0.34 | 10402 | 75626 | 86707 | 0.99 |
| openmp | 16 | 1 | 0.0 | 134.9 | 0.82 | 362.2 | 0.0 | 502.3 | 498-561 | 2.99 | 0.19 | 10269 | 75896 | 86863 | 0.99 |
| mpi | 1 | 1 | 404.0 | 751.0 | 0.09 | 771.2 | 413.8 | 2374.6 | 2234-2528 | 0.63 | 0.63 | 10148 | 73811 | 86712 | 0.99 |
| mpi | 2 | 2 | 358.0 | 480.6 | 0.12 | 460.0 | 486.1 | 1808.8 | 1667-1850 | 0.83 | 0.42 | 10194 | 77624 | 89923 | 0.96 |
| mpi | 4 | 4 | 353.7 | 287.5 | 0.14 | 255.2 | 529.2 | 1445.7 | 1431-1500 | 1.04 | 0.26 | 10211 | 77883 | 89927 | 0.96 |
| mpi | 8 | 8 | 410.1 | 231.3 | 0.13 | 166.8 | 543.4 | 1367.9 | 1339-1445 | 1.10 | 0.14 | 10005 | 76701 | 88282 | 0.97 |
| mpi | 16 | 16 | 580.1 | 221.6 | 0.13 | 121.3 | 823.7 | 1785.4 | 1753-1842 | 0.84 | 0.05 | 10222 | 77406 | 89997 | 0.95 |
