# Results

One benchmark session of all three versions on the 61 dataset images, measured the same way (method and analysis: [docs/performance_analysis.md](../docs/performance_analysis.md)). To reproduce, from the project root:

```bash
python scripts/run_benchmarks.py      # about 1 hour: writes raw/
python scripts/analyze_results.py     # writes processed/ and graphs/
```

- `raw/sequential/`, `raw/openmp/`, `raw/mpi/`: every run. `<prefix>_times.csv` has one row per run (columns explained in `scripts/run_benchmarks.py`), `<prefix>_run.txt` the programs' console output, `manifest.json` the machine and settings. Prefixes: `sequential`, `openmp_t<threads>`, `mpi_n<processes>`.
- `processed/medians.csv`: median of the 5 runs per version, thread/process count and image.
- `processed/summary.csv`, `processed/summary.md`: sums over the images, speedup and efficiency.
- `graphs/`: speedup, efficiency, processing time by stage, whole program time.
- `raw/previous/`: earlier results, measured differently (single runs, different machines or methods). Kept for reference; not used in the analysis.
