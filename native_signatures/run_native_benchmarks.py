"""Build and benchmark the native LESS, MEDS, and ALTEQ signature schemes.

Each scheme is compiled together with ``bench_nist_sign.c`` (a common timing
harness against the NIST signature API) and run on the current machine. Results
are appended to a CSV file together with machine, compiler, and source-commit
information, so that the native schemes can be compared with GATOR on the
same hardware.

The source lists and flags mirror the upstream release/speed builds (LESS:
CMakeLists, MEDS: ref/Makefile, ALTEQ: Makefile speed target, including -flto
and, with GCC, -fwhole-program). Reference builds additionally use -O3
-march=native, as the GATOR native modules do. Recipes restricted to one
architecture (AVX2: x86-64, NEON: arm64) are skipped elsewhere.

The sources live in this directory (LESS and MEDS as git submodules, ALTEQ as
an unpacked submission package); see README.md.

Example:
    python3 native_signatures/run_native_benchmarks.py --iterations 100
"""

from __future__ import annotations

import argparse
import csv
import datetime as dt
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

X86 = ("x86_64", "amd64")
ARM = ("arm64", "aarch64")


@dataclass
class Recipe:
    """How to compile one parameter set of one native scheme with the harness."""

    root: str  # directory relative to native_signatures/
    sources: list[str]  # relative to root
    include_dirs: list[str] = field(default_factory=list)  # relative to root
    defines: list[str] = field(default_factory=list)
    cflags: list[str] = field(default_factory=list)
    gcc_only_cflags: list[str] = field(default_factory=list)  # e.g. -fwhole-program (unknown to clang)
    libs: list[str] = field(default_factory=list)
    arch: tuple[str, ...] = ()  # empty: any architecture
    init_header: str | None = None  # relative to native_signatures/
    smlen_type: str | None = None  # override for HARNESS_SMLEN_T
    openssl: bool = False
    # Headers generated before compiling: {file name in the build dir: command run in root}.
    generated: dict[str, list[str]] = field(default_factory=dict)


LESS_SOURCES = [
    "lib/codes.c", "lib/fips202.c", "lib/keccakf1600.c", "lib/LESS.c", "lib/monomial.c",
    "lib/rng.c", "lib/seedtree.c", "lib/sign.c", "lib/utils.c", "lib/sort.c",
    "lib/canonical.c", "lib/transpose.c",
]
LESS_252_192 = ["-DCATEGORY=252", "-DTARGET=192", "-DNDEBUG"]
ALTEQ_CORE = ["atf.c", "compress.c", "expand.c", "field.c", "matrix.c", "sign.c"]
ALTEQ_FE1_API = ["cat", "api/head_api.h", "api/api_fe1.h", "api/tail_api.h"]  # Balanced-I

RECIPES: dict[str, Recipe] = {
    # LESS-252-192 (round-2 parameters; LESS tag v2.0.0)
    "LESS-252-192-ref": Recipe(
        root="LESS/Reference_Implementation",
        sources=LESS_SOURCES,
        include_dirs=["include"],
        defines=LESS_252_192,
        cflags=["-O3", "-march=native", "-mtune=native", "-ftree-vectorize", "-funroll-loops", "-flto"],
        init_header="init/less_csprng.h",
    ),
    "LESS-252-192-avx2": Recipe(
        root="LESS/Optimized_Implementation/avx2",
        sources=LESS_SOURCES + ["lib/transpose_avx2.c", "lib/KeccakP-1600-AVX2.s"],
        include_dirs=["include"],
        defines=["-DUSE_AVX2"] + LESS_252_192,
        cflags=["-O3", "-mavx2", "-mavx", "-mbmi2", "-mbmi", "-ftree-vectorize", "-funroll-loops", "-flto"],
        arch=X86,
        init_header="init/less_csprng.h",
    ),
    "LESS-252-192-neon": Recipe(
        root="LESS/Optimized_Implementation/neon",
        sources=LESS_SOURCES + ["lib/transpose_neon.c"],
        include_dirs=["include"],
        defines=["-DUSE_NEON"] + LESS_252_192,
        cflags=["-O3", "-march=native", "-flax-vector-conversions", "-ftree-vectorize", "-funroll-loops"],
        arch=ARM,
        init_header="init/less_csprng.h",
    ),
    # MEDS-9923 (MEDS tag v1.1.0; the reference implementation is also the optimized one)
    "MEDS-9923-ref": Recipe(
        root="MEDS/ref",
        sources=["meds.c", "util.c", "seed.c", "osfreq.c", "fips202.c", "matrixmod.c", "bitstream.c", "randombytes.c"],
        include_dirs=["NIST"],
        defines=["-DMEDS9923"],
        cflags=["-O3", "-march=native"],
        libs=["-lssl", "-lcrypto"],
        init_header="init/nist_drbg.h",
        openssl=True,
        generated={
            "params.h": [sys.executable, "-I", "params.py", "-p"],
            "api.h": [sys.executable, "-I", "params.py", "-a", "MEDS9923"],
        },
    ),
    # ALTEQ Balanced-I (api_fe1: n=13, r=84, K=22, C=7; ALTEQ_code_2024.03.05)
    "ALTEQ-Balanced-I-avx2": Recipe(
        root="ALTEQ/Optimized_Implementation",
        sources=ALTEQ_CORE + ["aes/aes256ctr.c", "aes/aes256.c", "keccak/KeccakSponge.c", "keccak/KeccakP-1600-AVX2.s"],
        include_dirs=[".", "aes", "keccak"],
        cflags=["-O3", "-mavx2", "-mssse3", "-maes", "-flto", "-funroll-loops", "-Wno-unused-function"],
        gcc_only_cflags=["-fwhole-program"],
        libs=["-lcrypto"],
        arch=X86,
        init_header="init/nist_drbg.h",
        smlen_type="uint64_t",
        openssl=True,
        generated={"api.h": ALTEQ_FE1_API},
    ),
    "ALTEQ-Balanced-I-ref": Recipe(
        root="ALTEQ/Reference_Implementation",
        sources=ALTEQ_CORE + ["aes/aes256.c", "keccak/Keccak-readable-and-compact.c"],
        include_dirs=[".", "aes", "keccak"],
        defines=["-DVEC_MODE"],
        cflags=["-O3", "-march=native", "-flto", "-funroll-loops", "-Wno-unused-function"],
        gcc_only_cflags=["-fwhole-program"],
        libs=["-lcrypto"],
        init_header="init/nist_drbg.h",
        smlen_type="uint64_t",
        openssl=True,
        generated={"api.h": ALTEQ_FE1_API},
    ),
}


def run(cmd: list[str], **kw) -> str:
    return subprocess.run(cmd, check=True, capture_output=True, text=True, **kw).stdout


def machine() -> str:
    return platform.machine().lower()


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


def openssl_flags() -> list[str]:
    prefix = os.environ.get("OPENSSL_DIR") or os.environ.get("OPENSSL_ROOT_DIR")
    if not prefix and sys.platform == "darwin" and shutil.which("brew"):
        try:
            prefix = run(["brew", "--prefix", "openssl@3"]).strip()
        except subprocess.CalledProcessError:
            prefix = None
    return [f"-I{prefix}/include", f"-L{prefix}/lib"] if prefix else []


def source_commit(root: Path) -> str:
    try:
        return run(["git", "-C", str(root), "describe", "--tags", "--always", "--dirty"]).strip()
    except (OSError, subprocess.CalledProcessError):
        return "not-a-git-checkout"


def build(name: str, recipe: Recipe, cc: str, build_root: Path, is_clang: bool) -> tuple[Path, list[str]]:
    root = HERE / recipe.root
    if not root.is_dir():
        raise FileNotFoundError(f"{root} not found; see native_signatures/README.md")
    out_dir = build_root / name
    out_dir.mkdir(parents=True, exist_ok=True)
    for header, cmd in recipe.generated.items():
        (out_dir / header).write_text(run(cmd, cwd=root))
    sources = [str(root / s) for s in recipe.sources]
    missing = [s for s in sources if not Path(s).exists()]
    if missing:
        raise FileNotFoundError(f"{name}: missing sources {missing}")
    defines = list(recipe.defines)
    if recipe.init_header:
        defines.append(f'-DHARNESS_INIT_HEADER="{HERE / recipe.init_header}"')
    if recipe.smlen_type:
        defines.append(f"-DHARNESS_SMLEN_T={recipe.smlen_type}")
    includes = [f"-I{out_dir}"] + [f"-I{root / d}" for d in recipe.include_dirs]
    extra = openssl_flags() if recipe.openssl else []
    cflags = list(recipe.cflags) + ([] if is_clang else list(recipe.gcc_only_cflags))
    binary = out_dir / "bench"
    cmd = [cc, *cflags, *defines, *includes, *extra, str(HARNESS), *sources, "-o", str(binary), *recipe.libs]
    subprocess.run(cmd, check=True)
    return binary, cflags + recipe.defines


def main(argv: list[str] | None = None) -> None:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--schemes", default="all", help="Comma-separated recipe names, or 'all'.")
    parser.add_argument("--list", action="store_true", help="List the recipes and exit.")
    parser.add_argument("--iterations", type=int, default=100)
    parser.add_argument("--mlen", type=int, default=32, help="Message length in bytes.")
    parser.add_argument("--cc", default=os.environ.get("CC", "cc"))
    parser.add_argument("--pin-cpu", type=int, default=None, help="Linux only: run pinned to this core (taskset).")
    parser.add_argument("--build-dir", type=Path, default=HERE / "build")
    parser.add_argument("--out", type=Path, default=None, help="CSV to append to (default: results/<host>.csv).")
    args = parser.parse_args(argv)

    if args.list:
        for name, recipe in RECIPES.items():
            print(f"{name:24s} {recipe.root}  arch={','.join(recipe.arch) or 'any'}")
        return
    names = list(RECIPES) if args.schemes == "all" else args.schemes.split(",")
    out = args.out or HERE / "results" / f"{socket.gethostname()}.csv"
    out.parent.mkdir(parents=True, exist_ok=True)
    compiler_version = run([args.cc, "--version"])
    compiler = compiler_version.splitlines()[0]
    is_clang = "clang" in compiler_version.lower()
    new_file = not out.exists()

    with out.open("a", newline="") as handle:
        writer = csv.DictWriter(handle, fieldnames=RESULT_FIELDS + META_FIELDS)
        if new_file:
            writer.writeheader()
        for name in names:
            recipe = RECIPES[name]
            if recipe.arch and machine() not in recipe.arch:
                print(f"{name}: skipped (needs {'/'.join(recipe.arch)}, this is {machine()})")
                continue
            binary, flags = build(name, recipe, args.cc, args.build_dir, is_clang)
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
            print(
                f"{name}: sign {float(row['sign_ms_median']):.3f} ms (median), "
                f"verify {float(row['verify_ms_median']):.3f} ms, "
                f"sig {float(row['sig_bytes_mean']):.0f} B (max {row['sig_bytes_max']}), pk {row['pk_bytes']} B"
            )
    print(f"Results appended to {out}")


if __name__ == "__main__":
    main()
