#!/usr/bin/env python3
"""Run the three versions on every dataset image with one common method.

Method (the same for sequential, OpenMP and MPI):
  - every image in the dataset folder, in name order;
  - each run is a new process started from the project root, exactly as a user
    runs it, and the stage times are the ones the program prints;
  - OpenMP threads and MPI processes use the same counts (--counts);
  - every (version, count) is run --runs times per image. The runs are
    interleaved: for each image and each pass, all configurations run once in
    a shuffled order, so slow drift of the machine (heat, turbo, background
    work) spreads over all versions instead of hitting the last ones;
  - the sequential baseline is always measured in the same session.

This script only measures. scripts/analyze_results.py takes the medians and
computes speedup, efficiency, tables and graphs.

Output in results/raw/<version>/ (old files of the versions run are removed):
  <prefix>_times.csv   one row per run. Columns: image, pixels, requested
                       (threads/processes asked for), used (threads OpenMP
                       actually used: one per 32768 pixels at most; MPI and
                       sequential use what was requested), run (pass 1..runs),
                       attempts (launches needed; MS-MPI's mpiexec sometimes
                       fails to start), then the stage times in ms as printed
                       (scatter and gather are MPI only, 0 otherwise).
  <prefix>_run.txt     the programs' console output, every run.
  manifest.json        date, machine, method and image list of the session.
  prefixes: sequential, openmp_t<k>, mpi_n<k>.

Usage (from the project root, after building in Release; about 1 hour):
  python scripts/run_benchmarks.py
  python scripts/run_benchmarks.py --runs 3 --counts 1 2 4
  python scripts/run_benchmarks.py --mpiexec mpirun --mpiexec-args "--oversubscribe"
"""

import argparse
import csv
import datetime
import json
import os
import platform
import random
import re
import shlex
import shutil
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent

STAGES = {"Load": "load_ms", "Scatter": "scatter_ms", "Histogram": "histogram_ms",
          "CDF + LUT": "cdf_lut_ms", "Transform": "transform_ms", "Gather": "gather_ms",
          "Save": "save_ms", "Total": "total_ms"}
REQUIRED = ["Image", "Load", "Histogram", "CDF + LUT", "Transform", "Save", "Total"]
LINE = re.compile(r"^(Image|Output|Threads|Processes|Load|Scatter|Histogram|CDF \+ LUT|"
                  r"Transform|Gather|Save|Total):\s+(.*)$")
PIXELS = re.compile(r", (\d+) pixels\)")
IMAGE_EXTENSIONS = {".jpg", ".jpeg", ".png", ".bmp", ".tga", ".gif", ".pgm", ".ppm"}
ATTEMPTS = 3


def find_executable(build_dir, name):
    for folder in (build_dir / "Release", build_dir):
        for candidate in (folder / (name + ".exe"), folder / name):
            if candidate.is_file():
                return candidate
    sys.exit(f"Cannot find the '{name}' executable in {build_dir}. Build it first "
             "(cmake --build build --config Release).")


def kill_tree(process):
    """Stops a hung run, including the processes mpiexec started."""
    if os.name == "nt":
        subprocess.run(["taskkill", "/T", "/F", "/PID", str(process.pid)], capture_output=True)
    else:
        process.kill()


def run_once(cmd, timeout, log):
    """Runs one program; returns (printed fields, attempts), or (None, attempts)."""
    for attempt in range(1, ATTEMPTS + 1):
        process = subprocess.Popen(cmd, cwd=ROOT, stdout=subprocess.PIPE, stderr=subprocess.PIPE,
                                   encoding="utf-8", errors="replace")
        try:
            out, err = process.communicate(timeout=timeout)
        except subprocess.TimeoutExpired:
            kill_tree(process)
            out, err = process.communicate()
            err = f"timed out after {timeout} s. {err}"
        fields = {}
        for line in out.splitlines():
            match = LINE.match(line.strip())
            if match:
                fields[match.group(1)] = match.group(2).strip()
        if (process.returncode == 0 and all(k in fields for k in REQUIRED)
                and PIXELS.search(fields["Image"])):
            log.write(out.rstrip() + "\n\n")
            return fields, attempt
        print(f"    attempt {attempt} failed (exit code {process.returncode}): {' '.join(cmd)}\n"
              f"    {(err.strip() or out.strip())[:300]}")
    return None, ATTEMPTS


def ms(fields, stage):
    return float(fields[stage].split()[0]) if stage in fields else 0.0


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--runs", type=int, default=5, help="runs per image (default 5)")
    parser.add_argument("--counts", type=int, nargs="+", default=[1, 2, 4, 8, 16],
                        help="OpenMP thread and MPI process counts (default 1 2 4 8 16)")
    parser.add_argument("--versions", nargs="+", default=["openmp", "mpi"],
                        choices=["openmp", "mpi"],
                        help="parallel versions to run (sequential always runs)")
    parser.add_argument("--images", default="Grayscale images", help="dataset folder")
    parser.add_argument("--build", default="build", help="CMake build folder")
    parser.add_argument("--mpiexec", default="mpiexec", help="MPI launcher (mpiexec or mpirun)")
    parser.add_argument("--mpiexec-args", default="",
                        help='extra launcher options, e.g. "--oversubscribe" for Open MPI')
    parser.add_argument("--timeout", type=int, default=300, help="seconds per run (default 300)")
    parser.add_argument("--seed", type=int, default=1, help="seed of the shuffled order")
    args = parser.parse_args()

    if args.runs < 1 or min(args.counts) < 1:
        sys.exit("--runs and --counts must be positive")
    counts = sorted(set(args.counts))
    images_dir = (ROOT / args.images).resolve()
    if not images_dir.is_dir():
        sys.exit(f"No folder {images_dir}")
    images = sorted(p for p in images_dir.iterdir()
                    if p.is_file() and p.suffix.lower() in IMAGE_EXTENSIONS)
    if not images:
        sys.exit(f"No images found in {images_dir}")
    if "mpi" in args.versions and shutil.which(args.mpiexec) is None:
        sys.exit(f"Cannot find the MPI launcher '{args.mpiexec}' (see --mpiexec)")

    # Every configuration: (version, count, file prefix, command builder).
    exes = {v: find_executable(ROOT / args.build, v) for v in ["sequential"] + args.versions}
    configs = [("sequential", 1, "sequential", lambda img, c: [str(exes["sequential"]), img])]
    for c in counts:
        if "openmp" in args.versions:
            configs.append(("openmp", c, f"openmp_t{c}",
                            lambda img, c: [str(exes["openmp"]), img, str(c)]))
        if "mpi" in args.versions:
            configs.append(("mpi", c, f"mpi_n{c}",
                            lambda img, c: [args.mpiexec, "-n", str(c),
                                            *shlex.split(args.mpiexec_args),
                                            str(exes["mpi"]), img]))

    # Start clean: old files of these versions would mix with the new session.
    for version in {c[0] for c in configs}:
        folder = ROOT / "results" / "raw" / version
        folder.mkdir(parents=True, exist_ok=True)
        for old in list(folder.glob("*_times.csv*")) + list(folder.glob("*_run.txt")) + \
                list(folder.glob("manifest.json")):
            old.unlink()
        (ROOT / "output" / version).mkdir(parents=True, exist_ok=True)

    manifest = {
        "session": datetime.datetime.now().isoformat(timespec="seconds"),
        "machine": {"platform": platform.platform(), "processor": platform.processor(),
                    "logical_cpus": os.cpu_count()},
        "method": {"runs": args.runs, "counts": counts, "order": "interleaved, shuffled",
                   "seed": args.seed, "mpiexec": [args.mpiexec, *shlex.split(args.mpiexec_args)]},
        "images": [p.name for p in images],
    }

    columns = ["image", "pixels", "requested", "used", "run", "attempts", *STAGES.values()]
    writers, files = {}, []
    for version, count, prefix, _ in configs:
        folder = ROOT / "results" / "raw" / version
        csv_file = open(folder / f"{prefix}_times.csv.partial", "w", newline="", encoding="utf-8")
        log_file = open(folder / f"{prefix}_run.txt", "w", encoding="utf-8")
        files += [csv_file, log_file]
        writer = csv.DictWriter(csv_file, fieldnames=columns)
        writer.writeheader()
        writers[prefix] = (writer, csv_file, log_file)

    rng = random.Random(args.seed)
    total_runs = len(images) * args.runs * len(configs)
    done = 0
    try:
        for image in images:
            # Relative to the project root when inside it, as the reports show.
            name = image.relative_to(ROOT).as_posix() if ROOT in image.parents else str(image)
            for run in range(1, args.runs + 1):
                order = configs[:]
                rng.shuffle(order)
                for version, count, prefix, build in order:
                    writer, csv_file, log_file = writers[prefix]
                    fields, attempts = run_once(build(name, count), args.timeout, log_file)
                    if fields is None:
                        sys.exit(f"{prefix}: {image.name} failed {ATTEMPTS} times; stopping. "
                                 "The finished rows are in the .partial files.")
                    used = fields.get("Threads", fields.get("Processes", str(count))).split()[0]
                    row = {"image": image.name, "pixels": PIXELS.search(fields["Image"]).group(1),
                           "requested": count, "used": used, "run": run, "attempts": attempts}
                    row.update({col: ms(fields, stage) for stage, col in STAGES.items()})
                    writer.writerow(row)
                    csv_file.flush()
                    done += 1
            print(f"[{done}/{total_runs}] {image.name}")
    finally:
        for f in files:
            f.close()

    # Complete: publish the CSVs and the manifest of this session.
    for version, count, prefix, _ in configs:
        folder = ROOT / "results" / "raw" / version
        os.replace(folder / f"{prefix}_times.csv.partial", folder / f"{prefix}_times.csv")
    for version in {c[0] for c in configs}:
        (ROOT / "results" / "raw" / version / "manifest.json").write_text(
            json.dumps(manifest, indent=2) + "\n", encoding="utf-8")
    print("Done. Next: python scripts/analyze_results.py")


if __name__ == "__main__":
    main()
