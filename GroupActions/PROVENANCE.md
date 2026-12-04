# Provenance of the group-action code

Each native group action in GATOR has two parts:

- a **core**: the arithmetic of the scheme the action comes from (LESS, MEDS,
  ALTEQ, CSIDH/CSI-FiSh), compiled from that scheme's upstream implementation;
- a **wrapper** written for GATOR, `GroupActions/<Action>/<Action>Action.{hpp,cpp}`,
  which exposes the core as a group action (group operation, inverse,
  `element_from_16_bytes`, action, inverse action, serialization) to the protocol in
  `AdaptorSignatureC/`.

The upstream implementations are in `native_signatures/`: git submodules, except
ALTEQ, whose package is downloaded and checked by `make fetch-alteq`. These are
the same sources that `native_signatures/run_native_benchmarks.py` benchmarks as
stand-alone signature schemes. The build (`cmake/NativeCores.cmake`) compiles the
listed upstream files directly from there; only for CSIDH a few files are compiled
from edited copies in the build tree. Anything GATOR adds to or changes in
upstream code is listed below, per action.

Each action is built into its own Python modules (`adaptor_signature_c_<action>`
for the protocol; `less_action_py`, `meds_action_py`, `alteq_action_py` and
`csidh_py` for the Python reference code). No binary
contains two cores, so upstream symbol names are kept as they are.

| Action | Upstream source | Version | Changes to upstream code |
|---|---|---|---|
| LESS | `native_signatures/LESS` | v2.0.0 (`c575939`) | none |
| MEDS | `native_signatures/MEDS` | v1.1.0 (`cb7df5b`) | one added function (`pmod_mat_rref`), in a separate file |
| ALTEQ | `native_signatures/ALTEQ` (downloaded) | `ALTEQ_code_2024.03.05` | three added functions, in a separate file that includes `atf.c`/`matrix.c`; strictly reduced inverses (edge-case fix) |
| CSIDH, CSI-FiSh | `native_signatures/CSI-FiSh` | `a7ccb87` (master) | build-time copies: `.hidden` in the x86-64 assembly; `rdtsc()` commented out off x86 |

## LESS

- **Upstream:** LESS round-2 implementation, tag `v2.0.0` (commit `c575939`).
- **Compiled:** `lib/{codes,fips202,keccakf1600,monomial,rng,utils}.c` of the
  selected implementation, set by CMake's `LESS_IMPLEMENTATION`. `AUTO` (the default)
  picks `Optimized_Implementation/` with `neon/include` on arm64 or `avx2/include`
  (plus `avx2/lib/KeccakP-1600-AVX2.s` on Linux) on x86-64, and
  `Reference_Implementation/` otherwise. On macOS the AVX2 build uses the reference
  `keccakf1600.c` instead of the assembly. The parameter set is `CATEGORY=252`,
  `TARGET=192`, i.e. LESS-252-192. Extra compiler flags (`cmake/NativeCores.cmake`):
  `-mavx2 -mavx -mbmi2 -mbmi` for AVX2, `-flax-vector-conversions` for NEON.
- **Not compiled:** the signature scheme itself (`LESS.c`, `sign.c`, `seedtree.c`,
  `canonical.c`, `sort.c`, `transpose.c`).
- **Changes:** none.
- **Wrapper:** `GroupActions/LESS/LESSAction.{hpp,cpp}`. The group consists of
  monomial matrices and the set of generator matrices in RREF. It uses
  `generator_sample`, `generator_rref_expand`, `generator_monomial_mul`,
  `compress_rref` and `expand_to_rref` (`codes.h`), `monomial_sample_prikey` and
  `monomial_inv` (`monomial_mat.h`), and `fq_mul` (`fq_arith.h`).

## MEDS

- **Upstream:** MEDS reference implementation (also the optimized one), tag
  `v1.1.0` (commit `cb7df5b`), directory `ref/`.
- **Compiled:** `util.c`, `fips202.c` and `matrixmod.c`, with `-DMEDS9923` (CMake's
  `MEDS_PARAM`). As in upstream's Makefile, `params.h` (all parameter sets) and
  `api.h` are generated into the build directory by upstream's `params.py`
  (`params.py -p`, `params.py -a MEDS9923`).
- **Not compiled:** the signature scheme (`meds.c`, `seed.c`, `bitstream.c`, ...) and
  `randombytes.c` (NIST's KAT DRBG). The wrapper samples with OpenSSL `RAND_bytes`.
- **Changes:** no upstream file is modified. GATOR adds `pmod_mat_rref` (reduced row
  echelon form with pivot columns, variable time) in
  `GroupActions/MEDS/meds_extensions.{c,h}`, compiled into the MEDS core.
- **Wrapper:** `GroupActions/MEDS/MEDSAction.{hpp,cpp}`. The group consists of pairs
  (A, B) of invertible matrices and the set of k-dimensional matrix codes, with
  generator matrices in RREF. It uses `pi`, `rnd_inv_matrix` and `rnd_sys_mat`
  (`util.h`), `pmod_mat_mul` and `pmod_mat_inv` (`matrixmod.h`), and `pmod_mat_rref`.
  Upstream `pi` takes non-const pointers but only reads its inputs, so the wrapper
  casts away `const` at that call.

## ALTEQ

- **Upstream:** ALTEQ round-1 package `ALTEQ_code_2024.03.05`
  (<https://pqcalteq.github.io/ALTEQ_code_2024.03.05.zip>). It is not in git:
  `make fetch-alteq` (`deploy/fetch_alteq.sh`) downloads it into
  `native_signatures/ALTEQ` and refuses sources that do not match the recorded tree
  digest (`deploy/common.sh`).
- **Compiled:** `Reference_Implementation/field.c`, and `atf.c` and `matrix.c`
  through `alteq_extensions.c` (below). `api.h` is generated from
  `api/head_api.h`, `api/api_${ALTEQ_API}.h` and `api/tail_api.h`, as upstream's
  Makefile does. The parameter set is CMake's `ALTEQ_API`, by default `lp1`
  (ShortSig-I). `atf.c` and `matrix.c` are identical in the reference and the
  optimized implementations. The optimized `field.c` is not used.
- **Not compiled:** the signature scheme (`sign.c`, `expand.c`, `compress.c`, the
  AES/Keccak code).
- **Changes:** no upstream file is modified. GATOR's additions are in
  `GroupActions/ALTEQ/alteq_extensions.{c,h}`. They need upstream's file-static
  helpers, so `alteq_extensions.c` `#include`s the unmodified `atf.c` and
  `matrix.c` and is compiled in their place. It adds:
  - `invertingOnATFS`: upstream's `invertingOnATF` for any number of forms and
    lanes, inverting the diagonal entry by entry instead of with the batched
    `setInversionModuloP_vec_C` (fixed to `NB32_VEC_C` lanes);
  - `actingOnATFS_n`: upstream's `actingOnATFS` for any number of forms and lanes.
    GATOR's single action uses `ALTEQ_SINGLE_ACTION_LANES` lanes (default 1);
  - `matrixMulColumnsRight`: applies column factors, or their inverses, to a
    matrix with `matrix.c`'s column helpers.

  It also fixes an upstream edge case. `reductionModuloP` and `inversionModuloP`
  reduce lazily, to [0, 2^32) instead of [0, p) with p = 2^32 - 5, so a value v < 5
  can come out as v + p. Upstream negates some of these values as `PRIME - x`, which
  wraps around for x > p and is then off by 5 mod p. As a result, the inverse of a
  column factor can be wrong when a diagonal entry is 1/2, 1/3 or 1/4, or when
  another entry of the inverse is congruent to 1, ..., 4: about 1e-9 per entry.
  This affects `columnInv_32_vec`, and through it `columnsDecomposition`, as well as
  `invertingOnATF`. GATOR therefore:
  - compiles `matrix.c` with `inversionModuloP` redirected (by a macro around the
    `#include`) to `inversionModuloP_strict`, which reduces the inverse strictly;
  - reduces the inverted diagonal and the inverse's entries strictly in
    `invertingOnATFS`.

  `tests/test_alteq.py` (`TestALTEQLazyReduction`) checks such inputs.
- **Wrapper:** `GroupActions/ALTEQ/ALTEQAction.{hpp,cpp}` (C++) on top of
  `GroupActions/ALTEQ/alteq_action_wrapper.{c,h}` (C). The group is invertible
  n x n matrices, stored as column factors, acting on alternating trilinear
  forms. The C wrapper uses
  `actingOnATFS_n`, `invertingOnATFS`, `columnsMatrix`, `columnsDecomposition` and
  `matrixMulColumnsRight`.

## CSIDH and CSI-FiSh

- **Upstream:** the CSI-FiSh implementation (which contains the CSIDH-512
  arithmetic), commit `a7ccb87`, directory `implementation/`.
- **Compiled:** `p512/constants.c`, `rng.c`, `mont.c`, `csidh.c`, `reduce.c` (which
  includes `pool.c`), `classgroup.c` (which includes `HKZbasis.c`), and the field
  arithmetic: `p512/uint.s` and `p512/fp.s` on x86-64 Linux, otherwise `uint.c` and
  `fp.c` (CMake's `CSIDH_USE_ASM`, default `AUTO`). The C files are compiled as ISO
  C11 (`-std=c11`), as in the native benchmark (upstream's Makefile uses `-std=c99`
  or `-std=c11`), with `-D_POSIX_C_SOURCE=200809L` on macOS. Upstream names its
  integer type `uint`, which `<sys/types.h>` also defines in GNU C mode and on macOS.
- **Not compiled:** the CSI-FiSh signature (`csifish.c`, `merkletree.c`), tests and
  benchmarks, and XKCP (see `xkcp_shim` below).
- **Changes**, applied by `cmake/PatchCsidh.cmake` to copies in the build tree (the
  submodule is not modified):
  - x86-64: `p512/fp.s` and `p512/uint.s` get `.hidden` for the data symbols they
    address RIP-relative (`p`, `fp_1`, `r_squared_mod_p`, `inv_min_p_mod_r`,
    `p_minus_2`, `p_minus_1_halves`, `pbits`, `uint_1`). Upstream links them into
    executables. A shared object (the Python modules) cannot be linked otherwise. Both
    files are assembled with `-Wa,--noexecstack`.
  - other architectures: `csidh.c` with its unused, x86-only `rdtsc()` helper
    commented out (the same edit as in the native benchmark).
- **GATOR additions** (in `GroupActions/CSIDH/`):
  - `group_wrapper.{hpp,cpp}`: C++ classes for curves, exponent-vector group elements
    (CSIDH), scalars modulo the class number (CSI-FiSh) and the action. They use
    `action` (`csidh.h`), and `init_classgroup`, `sample_from_classgroup`,
    `sample_mod_cn`, `mod_cn_2_vec` (`classgroup.c`) and `reduce` (`reduce.c`).
  - `csidh_upstream.hpp`: includes upstream `csidh.h` from C++, renaming `uint` to
    `uint_p512` while it does, because of the `<sys/types.h>` clash in C++. The
    layout is the same and C symbols are not mangled.
  - `xkcp_shim/libkeccak.a.headers/SimpleFIPS202.h`: upstream `parameters.h`
    includes XKCP for SHAKE128. This header computes SHAKE128 with OpenSSL instead
    of building XKCP. Among the compiled files, only `classgroup.c` uses it, to expand
    random seeds (`EXPAND` in `sample_mod_cn_with_seed`).
- **Wrapper:** `GroupActions/CSIDH/{CSIDHAction,CSIFiShAction}.{hpp,cpp}` on top of
  `group_wrapper`.
