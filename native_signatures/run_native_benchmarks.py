"""Build and benchmark the native LESS, MEDS, ALTEQ, and CSI-FiSh signature schemes.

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

The sources live in this directory (LESS, MEDS, and CSI-FiSh as git submodules,
ALTEQ as an unpacked submission package); see README.md.

Example:
    python3 native_signatures/run_native_benchmarks.py --iterations 100
"""

from __future__ import annotations

import argparse
import csv
import datetime as dt
import os
import platform
import re
import shutil
import socket
import subprocess
import sys
from collections.abc import Callable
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
    # Build from a copy of root in the build dir, so files can be edited (e.g. to select a
    # parameter set) and libraries built without touching the submodule.
    copy_tree: bool = False
    edit_files: dict[str, Callable[[str], str]] = field(default_factory=dict)  # applied to the copy
    non_x86_edits: dict[str, Callable[[str], str]] = field(default_factory=dict)  # only off x86-64
    prebuild: list[list[str]] = field(default_factory=list)  # commands run in the (copied) root
    x86_sources: list[str] = field(default_factory=list)  # added on x86-64
    other_sources: list[str] = field(default_factory=list)  # added on other architectures
    extra_sources: list[str] = field(default_factory=list)  # relative to native_signatures/
    extra_include_dirs: list[str] = field(default_factory=list)  # relative to native_signatures/, searched first
    lib_dirs: list[str] = field(default_factory=list)  # relative to root
    darwin_defines: list[str] = field(default_factory=list)
    gmp: bool = False
    max_iterations: int | None = None  # cap for slow schemes


LESS_SOURCES = [
    "lib/codes.c", "lib/fips202.c", "lib/keccakf1600.c", "lib/LESS.c", "lib/monomial.c",
    "lib/rng.c", "lib/seedtree.c", "lib/sign.c", "lib/utils.c", "lib/sort.c",
    "lib/canonical.c", "lib/transpose.c",
]
LESS_252_192 = ["-DCATEGORY=252", "-DTARGET=192", "-DNDEBUG"]
ALTEQ_CORE = ["atf.c", "compress.c", "expand.c", "field.c", "matrix.c", "sign.c"]
ALTEQ_FE1_API = ["cat", "api/head_api.h", "api/api_fe1.h", "api/tail_api.h"]  # Balanced-I


def csifish_parameters(depth: int, rounds: int, hashes_log2: int) -> Callable[[str], str]:
    """Select one parameter set in CSI-FiSh's parameters.h (2^depth curves, `rounds`
    rounds, 2^hashes_log2 slow-hash iterations), commenting out the default block."""

    def edit(text: str) -> str:
        out = []
        for line in text.splitlines():
            if re.match(r"\s*#define\s+(PK_TREE_DEPTH|ROUNDS|HASHES)\b", line):
                line = "// " + line
            out.append(line)
            if line.startswith("#define PARAMETERS_H"):
                out += [f"#define PK_TREE_DEPTH {depth}", f"#define ROUNDS {rounds}", f"#define HASHES (1<<{hashes_log2})"]
        return "\n".join(out) + "\n"

    return edit


def comment_out_rdtsc(text: str) -> str:
    """csidh.c defines an unused x86-only rdtsc() helper; comment it out off x86-64."""
    return re.sub(r"(static __inline__ uint64_t rdtsc\(void\)\s*\{.*?\n\})", r"/*\1*/", text, count=1, flags=re.S)


def csifish_recipe(depth: int, rounds: int, hashes_log2: int) -> Recipe:
    return Recipe(
        root="CSI-FiSh/implementation",
        sources=["p512/constants.c", "rng.c", "mont.c", "csidh.c", "csifish.c", "merkletree.c", "reduce.c", "classgroup.c"],
        x86_sources=["p512/uint.s", "p512/fp.s"],  # upstream default: assembly arithmetic
        other_sources=["uint.c", "fp.c"],  # upstream generic C arithmetic
        extra_sources=["shims/csifish/csifish_nist.c"],
        extra_include_dirs=["shims/csifish"],
        include_dirs=[".", "p512", "XKCP/bin/generic64"],
        lib_dirs=["XKCP/bin/generic64"],
        cflags=["-std=c11", "-march=native", "-O3"],
        # -std=c11 hides POSIX: the harness needs clock_gettime (glibc), and on macOS
        # this also drops the `uint` typedef of <sys/types.h>, which clashes with upstream's.
        defines=["-D_POSIX_C_SOURCE=200809L"],
        libs=["-lm", "-lgmp", "-lcrypto", "-lkeccak"],
        openssl=True,
        gmp=True,
        copy_tree=True,
        edit_files={"parameters.h": csifish_parameters(depth, rounds, hashes_log2)},
        non_x86_edits={"csidh.c": comment_out_rdtsc},
        prebuild=[["make", "-C", "XKCP", "generic64/libkeccak.a"]],
        max_iterations=20,
    )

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
    # CSI-FiSh (github.com/KULeuven-COSIC/CSI-FiSh @ a7ccb87), via shims/csifish. Parameter sets
    # from its parameters.h matching the two regimes of Table 3: 2 and 64 curves.
    "CSI-FiSh-d1-t56-k16": csifish_recipe(1, 56, 16),
    "CSI-FiSh-d6-t16-k16": csifish_recipe(6, 16, 16),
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


def gmp_flags() -> list[str]:
    prefix = os.environ.get("GMP_DIR")
    if not prefix and sys.platform == "darwin" and shutil.which("brew"):
        try:
            prefix = run(["brew", "--prefix", "gmp"]).strip()
        except subprocess.CalledProcessError:
            prefix = None
    return [f"-I{prefix}/include", f"-L{prefix}/lib"] if prefix else []


def short_hostname() -> str:
    """Host name without domain: cloud FQDNs can include the project ID."""
    return socket.gethostname().split(".")[0]


def is_x86() -> bool:
    return machine() in X86


def runnable(recipe: Recipe) -> bool:
    return not recipe.arch or machine() in recipe.arch


def source_commit(root: Path) -> str:
    try:
        return run(["git", "-C", str(root), "describe", "--tags", "--always", "--dirty"]).strip()
    except (OSError, subprocess.CalledProcessError):
        return "not-a-git-checkout"


def build(name: str, recipe: Recipe, cc: str, build_root: Path, is_clang: bool) -> tuple[Path, list[str]]:
    src_root = HERE / recipe.root
    if not src_root.is_dir():
        raise FileNotFoundError(f"{src_root} not found; see native_signatures/README.md")
    out_dir = build_root / name
    out_dir.mkdir(parents=True, exist_ok=True)
    root = src_root
    if recipe.copy_tree:
        root = out_dir / "src"
        shutil.copytree(src_root, root, symlinks=True, dirs_exist_ok=True)
        edits = dict(recipe.edit_files)
        if not is_x86():
            edits.update(recipe.non_x86_edits)
        for rel, edit in edits.items():
            path = root / rel
            path.write_text(edit(path.read_text()))
    for cmd in recipe.prebuild:
        step = subprocess.run(cmd, cwd=root, capture_output=True, text=True)
        if step.returncode:
            raise RuntimeError(f"{name}: prebuild step {cmd} failed:\n{step.stdout}\n{step.stderr}")
    for header, cmd in recipe.generated.items():
        (out_dir / header).write_text(run(cmd, cwd=root))
    rel_sources = recipe.sources + (recipe.x86_sources if is_x86() else recipe.other_sources)
    sources = [str(root / s) for s in rel_sources] + [str(HERE / s) for s in recipe.extra_sources]
    missing = [s for s in sources if not Path(s).exists()]
    if missing:
        raise FileNotFoundError(f"{name}: missing sources {missing}")
    defines = list(recipe.defines) + (list(recipe.darwin_defines) if sys.platform == "darwin" else [])
    if recipe.init_header:
        defines.append(f'-DHARNESS_INIT_HEADER="{HERE / recipe.init_header}"')
    if recipe.smlen_type:
        defines.append(f"-DHARNESS_SMLEN_T={recipe.smlen_type}")
    includes = (
        [f"-I{HERE / d}" for d in recipe.extra_include_dirs]
        + [f"-I{out_dir}"]
        + [f"-I{root / d}" for d in recipe.include_dirs]
    )
    lib_dirs = [f"-L{root / d}" for d in recipe.lib_dirs]
    extra = (openssl_flags() if recipe.openssl else []) + (gmp_flags() if recipe.gmp else [])
    cflags = list(recipe.cflags) + ([] if is_clang else list(recipe.gcc_only_cflags))
    binary = out_dir / "bench"
    cmd = [cc, *cflags, *defines, *includes, *extra, str(HARNESS), *sources, "-o", str(binary), *lib_dirs, *recipe.libs]
    subprocess.run(cmd, check=True)
    return binary, cflags + defines[: len(recipe.defines) + (len(recipe.darwin_defines) if sys.platform == "darwin" else 0)]


def main(argv: list[str] | None = None) -> None:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--schemes", default="all", help="Comma-separated recipe names, or 'all'.")
    parser.add_argument("--list", action="store_true", help="List the recipes and exit.")
    parser.add_argument("--count-runnable", action="store_true", help="Print how many recipes fit this CPU and exit.")
    parser.add_argument("--iterations", type=int, default=100)
    parser.add_argument("--mlen", type=int, default=32, help="Message length in bytes.")
    parser.add_argument("--cc", default=os.environ.get("CC", "cc"))
    parser.add_argument("--pin-cpu", type=int, default=None, help="Linux only: run pinned to this core (taskset).")
    parser.add_argument("--build-dir", type=Path, default=HERE / "build")
    parser.add_argument("--out", type=Path, default=None, help="CSV to append to (default: results/<host>.csv).")
    args = parser.parse_args(argv)

    if args.list:
        for name, recipe in RECIPES.items():
            cap = f"  max_iterations={recipe.max_iterations}" if recipe.max_iterations else ""
            print(f"{name:24s} {recipe.root}  arch={','.join(recipe.arch) or 'any'}{cap}")
        return
    if args.count_runnable:
        print(sum(1 for recipe in RECIPES.values() if runnable(recipe)))
        return
    names = list(RECIPES) if args.schemes == "all" else args.schemes.split(",")
    out = args.out or HERE / "results" / f"{short_hostname()}.csv"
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
            if not runnable(recipe):
                print(f"{name}: skipped (needs {'/'.join(recipe.arch)}, this is {machine()})")
                continue
            binary, flags = build(name, recipe, args.cc, args.build_dir, is_clang)
            iterations = min(args.iterations, recipe.max_iterations or args.iterations)
            cmd = [str(binary), str(iterations), str(args.mlen)]
            if args.pin_cpu is not None and shutil.which("taskset"):
                cmd = ["taskset", "-c", str(args.pin_cpu), *cmd]
            line = run(cmd).strip()
            row = dict(zip(RESULT_FIELDS, line.split(",")))
            row.update(
                recipe=name,
                date=dt.datetime.now().isoformat(timespec="seconds"),
                host=short_hostname(),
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
