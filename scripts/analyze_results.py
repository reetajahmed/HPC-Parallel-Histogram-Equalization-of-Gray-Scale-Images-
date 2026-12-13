#!/usr/bin/env python3
"""Turn results/raw/ (from run_benchmarks.py) into tables and graphs.

Times (docs/implementation_notes.md, "Comparing versions"):
  processing = scatter + histogram + CDF/LUT + transform + gather
               (no file I/O; scatter and gather are MPI's communication and
               are 0 for the other versions). This is the fair figure to
               compare the versions: each one includes allocating the full
               output once (in Transform for sequential and OpenMP, in Gather
               for MPI), so the single stages are not comparable across
               versions, only their sum.
  total      = what the program measures from before loading to after saving
               (MPI: on rank 0, without starting MPI). Saving the PNG takes
               most of it, so it hardly depends on the version.

For every (version, count, image), processing and total are computed for each
run, then the median over the runs is taken; the stage columns are medians of
their own. The tables sum these medians over all images, so the large images
weigh the most. Spread: run k of every image forms pass k (run_benchmarks.py
runs whole passes); min and max are the fastest and slowest pass.

  p = threads or processes requested. OpenMP uses at most one thread per
      32768 pixels, so on small images it uses fewer ("min used" column).
  speedup    S(p) = T_sequential / T_version(p)
  efficiency E(p) = S(p) / p

Writes results/processed/medians.csv (per image), summary.csv and summary.md,
and results/graphs/*.png when matplotlib is installed (pip install matplotlib).

Usage (from the project root): python scripts/analyze_results.py
"""

import csv
import json
import re
import statistics
import sys
from collections import defaultdict
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
RAW = ROOT / "results" / "raw"
PROCESSED = ROOT / "results" / "processed"
GRAPHS = ROOT / "results" / "graphs"
VERSIONS = ["sequential", "openmp", "mpi"]
STAGES = ["load_ms", "scatter_ms", "histogram_ms", "cdf_lut_ms", "transform_ms",
          "gather_ms", "save_ms", "total_ms"]
PROCESSING = ["scatter_ms", "histogram_ms", "cdf_lut_ms", "transform_ms", "gather_ms"]
NEEDED = {"image", "pixels", "requested", "used", "run"} | set(STAGES)
FILES = {"sequential": re.compile(r"^sequential_times\.csv$"),
         "openmp": re.compile(r"^openmp_t(\d+)_times\.csv$"),
         "mpi": re.compile(r"^mpi_n(\d+)_times\.csv$")}


def load_raw():
    """Returns ({(version, count): rows}, {version: manifest})."""
    configs, manifests = {}, {}
    for version in VERSIONS:
        folder = RAW / version
        if not folder.is_dir():
            continue
        manifest = folder / "manifest.json"
        if manifest.is_file():
            manifests[version] = json.loads(manifest.read_text(encoding="utf-8"))
        for path in sorted(folder.glob("*_times.csv")):
            match = FILES[version].match(path.name)
            if not match:
                continue
            with open(path, newline="", encoding="utf-8") as f:
                reader = csv.DictReader(f)
                if not NEEDED <= set(reader.fieldnames or []):
                    sys.exit(f"{path} is not in the format of run_benchmarks.py; "
                             "rerun the benchmark.")
                rows = list(reader)
            for row in rows:
                for s in STAGES:
                    row[s] = float(row[s])
                row["processing_ms"] = sum(row[s] for s in PROCESSING)
            count = int(match.group(1)) if match.groups() else 1
            configs[(version, count)] = rows
    return configs, manifests


def check_complete(configs, manifests):
    """All configurations must cover the same images with the same runs."""
    if ("sequential", 1) not in configs:
        sys.exit("results/raw/sequential/sequential_times.csv is missing: "
                 "run scripts/run_benchmarks.py first.")
    sessions = {m["session"] for m in manifests.values()}
    if len(sessions) > 1:
        print(f"WARNING: the versions come from different sessions {sorted(sessions)}; "
              "compare only results measured together.")
    expected = {(r["image"], r["run"]) for r in configs[("sequential", 1)]}
    for key, rows in configs.items():
        got = {(r["image"], r["run"]) for r in rows}
        if got != expected:
            missing = sorted({i for i, _ in expected - got})
            sys.exit(f"{key[0]} {key[1]}: runs differ from the sequential baseline "
                     f"(missing images: {missing[:5]}...). Rerun the benchmark.")
    return len({i for i, _ in expected}), len({r for _, r in expected})


def summarize(rows):
    by_image = defaultdict(list)
    for r in rows:
        by_image[r["image"]].append(r)
    medians = {image: {k: statistics.median(r[k] for r in rs) for k in STAGES + ["processing_ms"]}
               for image, rs in by_image.items()}
    t = {k: sum(m[k] for m in medians.values()) for k in STAGES + ["processing_ms"]}
    passes = defaultdict(float)
    for r in rows:
        passes[r["run"]] += r["processing_ms"]
    t["processing_min_ms"] = min(passes.values())
    t["processing_max_ms"] = max(passes.values())
    t["min_used"] = min(int(r["used"]) for r in rows)
    return medians, by_image, t


def main():
    configs, manifests = load_raw()
    images, runs = check_complete(configs, manifests)
    keys = sorted(configs, key=lambda k: (VERSIONS.index(k[0]), k[1]))
    PROCESSED.mkdir(parents=True, exist_ok=True)

    results = {key: summarize(configs[key]) for key in keys}
    base = results[("sequential", 1)][2]

    with open(PROCESSED / "medians.csv", "w", newline="", encoding="utf-8") as f:
        writer = csv.writer(f)
        writer.writerow(["version", "p", "image", "pixels"] + STAGES + ["processing_ms"])
        for key in keys:
            medians, by_image, _ = results[key]
            for image in sorted(medians):
                writer.writerow([*key, image, by_image[image][0]["pixels"]]
                                + [f"{medians[image][k]:.4f}" for k in STAGES + ["processing_ms"]])

    summary = []
    for version, count in keys:
        t = results[(version, count)][2]
        row = {"version": version, "p": count, "min_used": t["min_used"]}
        row.update({k: t[k] for k in STAGES + ["processing_ms", "processing_min_ms",
                                               "processing_max_ms"]})
        for what in ("processing", "total"):
            row[f"speedup_{what}"] = base[f"{what}_ms"] / t[f"{what}_ms"]
            row[f"efficiency_{what}"] = row[f"speedup_{what}"] / count
        summary.append(row)

    with open(PROCESSED / "summary.csv", "w", newline="", encoding="utf-8") as f:
        writer = csv.DictWriter(f, fieldnames=list(summary[0]))
        writer.writeheader()
        for row in summary:
            writer.writerow({k: (f"{v:.4f}" if isinstance(v, float) else v) for k, v in row.items()})

    machine = next(iter(manifests.values()), {}).get("machine", {})
    md = ["# Benchmark summary", "",
          f"{images} images, {runs} runs each; every value is a sum over the images of the "
          "per-image medians, in ms. "
          f"Machine: {machine.get('processor', '?')}, {machine.get('logical_cpus', '?')} logical CPUs. "
          f"Session: {', '.join(sorted({m['session'] for m in manifests.values()})) or '?'}.", "",
          "Processing = scatter + histogram + CDF/LUT + transform + gather (no file I/O); "
          "min-max = fastest and slowest pass. The single stages are not comparable across "
          "versions (see docs/implementation_notes.md), only Processing. "
          "Total includes loading and saving the image. S = T_sequential / T, E = S / p; "
          "p = threads/processes requested, min used = fewest threads OpenMP used on an image.", "",
          "| Version | p | min used | Scatter | Histogram | CDF+LUT | Transform | Gather "
          "| Processing | min-max | S (processing) | E (processing) | Load | Save | Total "
          "| S (total) |",
          "|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|"]
    for r in summary:
        md.append(f"| {r['version']} | {r['p']} | {r['min_used']} | {r['scatter_ms']:.1f} "
                  f"| {r['histogram_ms']:.1f} | {r['cdf_lut_ms']:.2f} | {r['transform_ms']:.1f} "
                  f"| {r['gather_ms']:.1f} | {r['processing_ms']:.1f} "
                  f"| {r['processing_min_ms']:.0f}-{r['processing_max_ms']:.0f} "
                  f"| {r['speedup_processing']:.2f} | {r['efficiency_processing']:.2f} "
                  f"| {r['load_ms']:.0f} | {r['save_ms']:.0f} | {r['total_ms']:.0f} "
                  f"| {r['speedup_total']:.2f} |")
    (PROCESSED / "summary.md").write_text("\n".join(md) + "\n", encoding="utf-8")
    print(f"wrote {PROCESSED / 'medians.csv'}, summary.csv and summary.md")

    try:
        import matplotlib
        matplotlib.use("Agg")
        import matplotlib.pyplot as plt
    except ImportError:
        print("matplotlib is not installed: graphs skipped (pip install matplotlib)")
        return
    GRAPHS.mkdir(parents=True, exist_ok=True)
    series = {v: [r for r in summary if r["version"] == v] for v in ("openmp", "mpi")}
    names = {"openmp": "OpenMP (threads)", "mpi": "MPI (processes)"}
    counts = sorted({r["p"] for r in summary if r["version"] != "sequential"})
    if not counts:
        print("no OpenMP or MPI results: graphs skipped")
        return
    cores = machine.get("logical_cpus")

    for metric, ylabel, ideal, file in (
            ("speedup_processing", "Speedup S(p)", counts, "speedup.png"),
            ("efficiency_processing", "Efficiency E(p)", [1] * len(counts), "efficiency.png")):
        fig, ax = plt.subplots(figsize=(6.5, 4.2))
        ax.plot(counts, ideal, "--", color="gray", label="Ideal")
        for v, rows in series.items():
            if rows:
                ax.plot([r["p"] for r in rows], [r[metric] for r in rows], "o-", label=names[v])
        ax.set_xscale("log", base=2)
        ax.set_xticks(counts)
        ax.set_xticklabels([str(c) for c in counts])
        ax.set_xlabel(f"Threads / processes p ({cores} logical CPUs)" if cores else
                      "Threads / processes p")
        ax.set_ylabel(ylabel)
        ax.set_title(f"{ylabel}, processing time (no file I/O)")
        ax.grid(True, alpha=0.3)
        ax.legend()
        fig.tight_layout()
        fig.savefig(GRAPHS / file, dpi=150)
        plt.close(fig)

    labels = [("Seq" if r["version"] == "sequential" else
               f"{'OMP' if r['version'] == 'openmp' else 'MPI'} {r['p']}") for r in summary]
    for parts, title, file in (
            ([("scatter_ms", "Scatter"), ("histogram_ms", "Histogram"), ("cdf_lut_ms", "CDF + LUT"),
              ("transform_ms", "Transform"), ("gather_ms", "Gather")],
             "Processing time by stage (no file I/O)", "stage_breakdown.png"),
            ([("load_ms", "Load"), ("processing_ms", "Processing"), ("save_ms", "Save")],
             "Whole program, including image I/O", "total_time.png")):
        fig, ax = plt.subplots(figsize=(9, 4.5))
        bottom = [0.0] * len(summary)
        for key, label in parts:
            values = [r[key] for r in summary]
            ax.bar(labels, values, bottom=bottom, label=label)
            bottom = [b + v for b, v in zip(bottom, values)]
        ax.set_ylabel(f"Time (ms, sum over {images} images)")
        ax.set_title(title)
        ax.legend()
        ax.grid(True, axis="y", alpha=0.3)
        plt.setp(ax.get_xticklabels(), rotation=45, ha="right")
        fig.tight_layout()
        fig.savefig(GRAPHS / file, dpi=150)
        plt.close(fig)
    print(f"wrote graphs to {GRAPHS}")


if __name__ == "__main__":
    main()
