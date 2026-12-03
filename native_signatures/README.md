# Native signature benchmarks

Benchmarks of the native LESS, MEDS, ALTEQ, and CSI-FiSh signature schemes on the
same machine as GATOR, for the comparison with the base scheme Σ_G in the paper
(Section 5.5, Table 7).

GATOR's group actions are built from the same sources: see
`GroupActions/PROVENANCE.md` for which files are compiled and what GATOR adds or changes.

- `bench_nist_sign.c`: common timing harness against the NIST signature API
  (`crypto_sign_keypair`, `crypto_sign`, `crypto_sign_open`). It reports public-key,
  secret-key and signature sizes, and mean/median key-generation, signing and
  verification times (plus TSC cycles for signing on x86).
- `run_native_benchmarks.py`: compiles each configured scheme together with the
  harness, runs it, and appends a CSV row to `results/<host>.csv`, including
  CPU, compiler, flags, and the source commit.

## Sources

| Scheme | Source | Version | Why this version |
|---|---|---|---|
| LESS | submodule `LESS` (github.com/less-sig/LESS) | tag `v2.0.0` | release matching the round-2 specification cited in the paper (LESS-252-192: t=192, w=36, s=2). The later `v2.1.x` ("CHES") code is faster. |
| MEDS | submodule `MEDS` (github.com/MEDSpqc/meds) | tag `v1.1.0` | same date (2023-07-26) as the MEDS specification cited in the paper |
| ALTEQ | `ALTEQ/`, unpacked, **not in git** | `ALTEQ_code_2024.03.05` | matches the cited specification (version 2024-03-05) |
| CSI-FiSh | submodule `CSI-FiSh` (github.com/KULeuven-COSIC/CSI-FiSh) | `a7ccb87` (master, 2023-06-24) | latest upstream; GATOR's CSIDH/CSI-FiSh actions are built from it |

```sh
# from the repository root
git submodule update --init native_signatures/LESS native_signatures/MEDS native_signatures/CSI-FiSh
# ALTEQ: download, unpack into native_signatures/ALTEQ/ and check (deploy/fetch_alteq.sh)
make fetch-alteq
```

ALTEQ package:
- URL: https://pqcalteq.github.io/ALTEQ_code_2024.03.05.zip
- SHA-256 of the zip: `92c935b1f6e1e062748eb25606a360b600acafe09476a32d8123b4c4c2d3007c`
- Digest of the unpacked tree (excluding `.DS_Store`):
  `a8349eae1760a23dba0facf5aac895e62a059bf334a19c3781d05a20e05ca05e`, computed with
  `cd ALTEQ && find . -type f ! -name .DS_Store | LC_ALL=C sort | xargs shasum -a 256 | shasum -a 256`

## Recipes

`python3 native_signatures/run_native_benchmarks.py --list` shows all recipes. Source lists and
flags mirror the upstream release/speed builds, including their link-time optimization (`-flto`,
and `-fwhole-program` for ALTEQ with GCC). Reference builds also use `-O3 -march=native`, like
GATOR's native modules. Each scheme's RNG is seeded by a small header in `init/`.

| Recipe | Parameter set | Architecture |
|---|---|---|
| `LESS-252-192-ref` | LESS-252-192 | any |
| `LESS-252-192-avx2` | LESS-252-192 | x86-64 |
| `LESS-252-192-neon` | LESS-252-192 | arm64 |
| `MEDS-9923-ref` | MEDS-9923 (reference = optimized, per the spec) | any |
| `ALTEQ-Balanced-I-avx2` | ALTEQ Balanced-I (`fe1`: n=13, r=84, K=22, C=7) | x86-64 |
| `ALTEQ-Balanced-I-ref` | ALTEQ Balanced-I | any |
| `CSI-FiSh-d1-t56-k16` | CSI-FiSh, 2^1 curves, 56 rounds, 2^16 slow-hash iterations | any (asm on x86-64) |
| `CSI-FiSh-d6-t16-k16` | CSI-FiSh, 2^6 curves, 16 rounds, 2^16 slow-hash iterations | any (asm on x86-64) |

Checked on an M1 Max: the four portable or arm64 recipes build, verify, and give the
specification sizes (LESS pk 13,940 B with an average signature of about 2,289 B; MEDS 9,923 / 9,896 B;
ALTEQ 8,040 / 15,928 B). The two x86-64 recipes were only cross-compiled (C files); their Keccak
AVX2 assembly uses ELF directives and needs a Linux x86-64 machine. Run them there first with
a few iterations.

CSI-FiSh notes:
- It has its own API, so `shims/csifish/` wraps `csifish_keygen/sign/verify` in the NIST API.
- Its parameters are a hard-coded block in `parameters.h`. The recipes build from a copy of the
  sources in the build directory, where only that block is replaced (the submodule stays
  untouched). The two parameter sets are from its own list and match the two regimes of Table 3.
- On x86-64 it uses its assembly field arithmetic (the upstream default), elsewhere its generic C.
  Off x86-64 only, an unused x86-only `rdtsc()` helper in `csidh.c` is commented out in the copy.
- Native CSI-FiSh uses its twisting trick and slow hash. XKCP is built with `xsltproc`.
- Iterations are capped at 20 (as for GATOR's CSI-FiSh tables), since key generation with 64
  curves takes seconds.

## Running

```sh
python3 native_signatures/run_native_benchmarks.py --iterations 100
# on Linux, optionally pin to one core:
python3 native_signatures/run_native_benchmarks.py --iterations 100 --pin-cpu 2
```

Use the same machine, compiler, and core pinning as for the GATOR benchmarks.
