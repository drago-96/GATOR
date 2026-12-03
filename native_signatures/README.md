# Native signature benchmarks

Benchmarks of the native LESS, MEDS, and ALTEQ signature schemes on the same
machine as GATOR, for the comparison with the base scheme Σ_G in the paper
(Section 5.5, Table 7).

- `bench_nist_sign.c`: common timing harness against the NIST signature API
  (`crypto_sign_keypair`, `crypto_sign`, `crypto_sign_open`). It reports public-key,
  secret-key and signature sizes, and mean/median key-generation, signing and
  verification times (plus TSC cycles for signing on x86).
- `run_native_benchmarks.py`: compiles each configured scheme together with the
  harness, runs it, and appends a CSV row to `results/<host>.csv`, including
  CPU, compiler, flags, and the source commit.

## Sources

LESS and MEDS are git submodules; ALTEQ has no git repository and is unpacked
from its submission package.

```sh
# from the repository root
git submodule add https://github.com/less-sig/LESS native_signatures/LESS
git submodule add https://github.com/MEDSpqc/meds native_signatures/MEDS
git -C native_signatures/MEDS checkout v1.0.1   # MEDS round-1 spec v1.0.1 (MEDS-9923)
# LESS: pin the tag matching the round-2 specification (LESS-252-192), to be confirmed.
```

ALTEQ: download the ALTEQ submission package (reference and AVX2-optimized
implementations, spec version 2024-03-05) and unpack it into
`native_signatures/ALTEQ/` (ignored by git, not committed). Record its URL and SHA-256 here:

- URL: _to be filled in_
- SHA-256: _to be filled in_

## Parameter sets

| Scheme | Parameter set | Notes |
|---|---|---|
| LESS | LESS-252-192 | AVX2 implementation on x86, reference elsewhere |
| MEDS | MEDS-9923 | reference implementation (also the optimized one, per the spec) |
| ALTEQ | Balanced-I (`fe1`: n=13, r=84, K=22, C=7) | AVX2-optimized and reference |

## Running

```sh
python3 native_signatures/run_native_benchmarks.py --iterations 100
# on Linux, optionally pin to one core:
python3 native_signatures/run_native_benchmarks.py --iterations 100 --pin-cpu 2
```

Use the same machine, compiler, and core pinning as for the GATOR benchmarks.
