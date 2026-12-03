"""Build and benchmark the native LESS, MEDS, and ALTEQ signature schemes.

Each scheme is compiled together with ``bench_nist_sign.c`` (a common timing
harness against the NIST signature API) and run on the current machine. Results
are appended to a CSV file together with machine, compiler, and source-commit
information, so that the native schemes can be compared with GATOR on the
same hardware.

The sources live in this directory (LESS and MEDS as git submodules, ALTEQ as
an unpacked submission package); see README.md.

Example:
    python3 native_signatures/run_native_benchmarks.py --iterations 100
"""

from __future__ import annotations

import argparse
import csv
import datetime as dt
import glob
import os
import platform
import shutil
import socket
import subprocess
import sys
from dataclasses import dataclass, field
from pathlib import Path

HERE = Path(__file__).resolve().parent
HARNESS = HERE / "bench_nist_sign.c"

RESULT_FIELDS = [
    "scheme",
    "iterations",
    "mlen",
    "pk_bytes",
    "sk_bytes",
    "sig_bytes_max",
    "sig_bytes_mean",
    "keygen_ms_mean",
    "keygen_ms_median",
    "sign_ms_mean",
    "sign_ms_median",
    "verify_ms_mean",
    "verify_ms_median",
    "sign_tsc_cycles_median",
]
META_FIELDS = ["recipe", "date", "host", "machine", "cpu", "compiler", "cflags", "source_commit"]


@dataclass
class Recipe:
    """How to compile one parameter set of one native scheme with the harness."""

    name: str
    root: str  # directory relative to native_signatures/
    sources: list[str]  # globs relative to root
    exclude: list[str] = field(default_factory=list)  # substrings of paths to drop
    include_dirs: list[str] = field(default_factory=list)  # relative to root
    defines: list[str] = field(default_factory=list)
    cflags: list[str] = field(default_factory=lambda: ["-O3", "-march=native"])
    x86_only_cflags: list[str] = field(default_factory=list)
    libs: list[str] = field(default_factory=list)
    nist_rng: bool = False  # implementation ships the NIST AES-CTR DRBG


# TODO: fill in once the sources are in place (they depend on the upstream
# directory layouts). Each entry must compile to a binary exposing the NIST API
# for exactly one parameter set:
#   LESS-252-192 (AVX2 on x86, reference elsewhere), MEDS-9923, ALTEQ Balanced-I
#   (optimized/AVX2 and reference).
RECIPES: dict[str, Recipe] = {}


def run(cmd: list[str], **kw) -> str:
    return subprocess.run(cmd, check=True, capture_output=True, text=True, **kw).stdout


def cpu_model() -> str:
    try:
        if sys.platform == "darwin":
            return run(["sysctl", "-n", "machdep.cpu.brand_string"]).strip()
        with open("/proc/cpuinfo") as handle:
            for line in handle:
                if line.startswith("model name"):
                    return line.split(":", 1)[1].strip()
    except (OSError, subprocess.CalledProcessError):
        pass
    return platform.processor() or "unknown"


def source_commit(root: Path) -> str:
    try:
        return run(["git", "-C", str(root), "rev-parse", "--short", "HEAD"]).strip()
    except (OSError, subprocess.CalledProcessError):
        return "not-a-git-checkout"


def build(recipe: Recipe, cc: str, build_dir: Path) -> tuple[Path, list[str]]:
    root = HERE / recipe.root
    if not root.is_dir():
        raise FileNotFoundError(f"{root} not found; see native_signatures/README.md")
    sources = sorted(
        {
            path
            for pattern in recipe.sources
            for path in glob.glob(str(root / pattern), recursive=True)
            if not any(token in path for token in recipe.exclude)
        }
    )
    if not sources:
        raise FileNotFoundError(f"no sources matched for {recipe.name}")
    cflags = list(recipe.cflags)
    if platform.machine().lower() in ("x86_64", "amd64"):
        cflags += recipe.x86_only_cflags
    defines = list(recipe.defines) + (["-DHARNESS_NIST_RNG"] if recipe.nist_rng else [])
    includes = [f"-I{root / d}" for d in recipe.include_dirs]
    out = build_dir / recipe.name
    cmd = [cc, *cflags, *defines, *includes, str(HARNESS), *sources, "-o", str(out), *recipe.libs]
    subprocess.run(cmd, check=True)
    return out, cflags + defines


def main(argv: list[str] | None = None) -> None:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--schemes", default="all", help="Comma-separated recipe names, or 'all'.")
    parser.add_argument("--iterations", type=int, default=100)
    parser.add_argument("--mlen", type=int, default=32, help="Message length in bytes.")
    parser.add_argument("--cc", default=os.environ.get("CC", "cc"))
    parser.add_argument("--pin-cpu", type=int, default=None, help="Linux only: run pinned to this core (taskset).")
    parser.add_argument("--build-dir", type=Path, default=HERE / "build")
    parser.add_argument("--out", type=Path, default=None, help="CSV to append to (default: results/<host>.csv).")
    args = parser.parse_args(argv)

    if not RECIPES:
        raise SystemExit("No recipes configured yet; see the TODO in run_native_benchmarks.py.")
    names = list(RECIPES) if args.schemes == "all" else args.schemes.split(",")
    args.build_dir.mkdir(parents=True, exist_ok=True)
    out = args.out or HERE / "results" / f"{socket.gethostname()}.csv"
    out.parent.mkdir(parents=True, exist_ok=True)
    compiler = run([args.cc, "--version"]).splitlines()[0]
    new_file = not out.exists()

    with out.open("a", newline="") as handle:
        writer = csv.DictWriter(handle, fieldnames=RESULT_FIELDS + META_FIELDS)
        if new_file:
            writer.writeheader()
        for name in names:
            recipe = RECIPES[name]
            binary, flags = build(recipe, args.cc, args.build_dir)
            cmd = [str(binary), str(args.iterations), str(args.mlen)]
            if args.pin_cpu is not None and shutil.which("taskset"):
                cmd = ["taskset", "-c", str(args.pin_cpu), *cmd]
            line = run(cmd).strip()
            row = dict(zip(RESULT_FIELDS, line.split(",")))
            row.update(
                recipe=name,
                date=dt.datetime.now().isoformat(timespec="seconds"),
                host=socket.gethostname(),
                machine=platform.machine(),
                cpu=cpu_model(),
                compiler=compiler,
                cflags=" ".join(flags),
                source_commit=source_commit(HERE / recipe.root),
            )
            writer.writerow(row)
            print(f"{name}: sign {row['sign_ms_median']} ms (median), sig {row['sig_bytes_mean']} B, pk {row['pk_bytes']} B")
    print(f"Results appended to {out}")


if __name__ == "__main__":
    main()
