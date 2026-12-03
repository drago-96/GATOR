# Provenance of the group-action code

Each native group action in GATOR has two parts:

- a **core**: the arithmetic of the scheme the action comes from (LESS, MEDS,
  ALTEQ, CSIDH/CSI-FiSh), compiled from that scheme's upstream implementation;
- a **wrapper** written for GATOR, `GroupActions/<Action>/<Action>Action.{hpp,cpp}`,
  which exposes the core as a group action (group operation, inverse,
  `element_from_16_bytes`, action, inverse action, serialization) to the protocol in
  `AdaptorSignatureC/`.

The upstream implementations are git submodules in `native_signatures/`, the same
checkouts that `native_signatures/run_native_benchmarks.py` benchmarks as
stand-alone signature schemes. The build (`cmake/NativeCores.cmake`) compiles the
listed upstream files directly from there. Anything GATOR adds to or changes in
upstream code is listed below, per action.

Each action is built into its own Python modules (`adaptor_signature_c_<action>`
for the protocol, `<action>_action_py` for the Python reference code). No binary
contains two cores, so upstream symbol names are kept as they are.

| Action | Upstream (submodule) | Version | Changes to upstream code |
|---|---|---|---|
| LESS | `native_signatures/LESS` | v2.0.0 (`c575939`) | none |
| MEDS | `native_signatures/MEDS` | v1.1.0 (`cb7df5b`) | one added function (`pmod_mat_rref`), in a separate file |

Not switched yet: ALTEQ and CSIDH/CSI-FiSh are still built from the copies in
`GroupActions/<Action>/`.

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
