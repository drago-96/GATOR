/* GATOR additions to the ALTEQ reference implementation (not in upstream ALTEQ),
 * used by alteq_action_wrapper.c. They need the file-static helpers of upstream's
 * atf.c and matrix.c, so this file includes those two upstream files unmodified and
 * is compiled in their place (cmake/NativeCores.cmake).
 *
 *  - invertingOnATFS: upstream's invertingOnATF (atf.c) for nb_atf forms and
 *    vec_size lanes instead of the fixed C and NB32_VEC_C; the diagonal is inverted
 *    entry by entry (invert_diagonal_vec) instead of with the batched
 *    setInversionModuloP_vec_C, which is fixed to NB32_VEC_C lanes.
 *  - actingOnATFS_n: upstream's actingOnATFS with nb_atf forms and vec_size lanes.
 *  - matrixMulColumnsRight: applies the column factors cols (or their inverses)
 *    to mat with matrix.c's columnMul_32_vec / columnInv_32_vec.
 */

#include "atf.c"
#include "matrix.c"

#include "alteq_extensions.h"

/* ---- additions to atf.c ---- */

static void invert_diagonal_vec(uint32_t *diagonal, const int vec_size)
{
  int i, r;
  for(i=0;i<N;i++)
    for (r = 0; r < vec_size; r++)
      diagonal[i*vec_size + r]=inversionModuloP(diagonal[i*vec_size + r]);
}

/* this one assumes every entry is already vectorized, including atf entries */
void
invertingOnATFS(uint32_t *atf_out, const uint32_t *atf_in, const uint32_t *columns, int nb_atf, int vec_size){
  int i,j,r;

  uint32_t* atf = (uint32_t*)_mm_malloc(sizeof(uint32_t) * N*N*N*vec_size, 64);
  uint32_t* diagonal = (uint32_t*)_mm_malloc(sizeof(uint32_t) * N*vec_size, 64);
  uint32_t* column = (uint32_t*)_mm_malloc(sizeof(uint32_t) * N*vec_size, 64);

  uint64_t* buf = (uint64_t*)_mm_malloc(sizeof(uint64_t) * N*N*vec_size, 64);

  /* make copies of the same ATF */
  decompressATFS_32_to_32_vecpacks(atf, atf_in, vec_size);

  for(i=0;i<N;i++)
    for (r = 0; r < vec_size; r++)
      diagonal[i*vec_size + r]=columns[i*(N+1)*vec_size + r];

  invert_diagonal_vec(diagonal, vec_size);

  for(j=N-1;j>=0;j--){
    for(i=0;i<N;i++)
      if (i!=j)
        for (r = 0; r < vec_size; r++)
          column[i*vec_size + r]=reductionModuloP(multiplicationModuloP((PRIME-diagonal[j*vec_size + r]),columns[(j*N+i)*vec_size + r]));
    for (r = 0; r < vec_size; r++)
      column[j*vec_size + r]=diagonal[j*vec_size + r];
    actingOnATFwColumn_vec32(atf, column, j, vec_size, buf);
  }

  /* compress many to many: output is NON-VECTORIZED (important because of challenge selection within pk) */
  compressATFS_32_to_32_vec(atf_out, atf, nb_atf, vec_size);

  /* free */
  _mm_free(atf);
  _mm_free(diagonal);
  _mm_free(column);
  _mm_free(buf);
}

/* Same as actingOnATFS, but with an explicit number of lanes (vec_size) and of
 * output forms (nb_atf <= vec_size). Used by GATOR's single action, which only
 * needs one lane, to avoid acting on NB32_VEC_ROUND redundant copies. */
void
actingOnATFS_n(uint32_t *atf_out, const uint32_t *atf_in, const uint32_t *columns, int nb_atf, int vec_size)
{
  int j;
  uint32_t* atfs = (uint32_t*)_mm_malloc(sizeof(uint32_t) * N*N*N*vec_size, 64);
  uint64_t* buf = (uint64_t*)_mm_malloc(sizeof(uint64_t) * N*N*vec_size, 64);

  decompressATFS_32_to_32_vecpacks(atfs, atf_in, vec_size);
  for(j=0;j<N;j++)
    actingOnATFwColumn_vec32(atfs, columns+j*N*vec_size, j, vec_size, buf);
  compressATFS_32_to_32_vec(atf_out, atfs, nb_atf, vec_size);

  _mm_free(atfs);
  _mm_free(buf);
}

/* ---- additions to matrix.c ---- */

void
matrixMulColumnsRight(uint32_t *mat, const uint32_t *cols, const int inverse, const int vec_size)
{
  int j;
  uint32_t *vec_col = (uint32_t*)_mm_malloc(sizeof(uint32_t) * N*vec_size, 64);

  if (!inverse) {
    for(j=N-1;j>=0;j--)
      columnMul_32_vec(mat, &(cols[j*N*vec_size]), j, 0, vec_size);
  } else {
    for(j=0;j<N;j++) {
      memcpy(vec_col, &(cols[j*N*vec_size]), sizeof(uint32_t) * N*vec_size);
      columnInv_32_vec(vec_col, j, vec_size);
      columnMul_32_vec(mat, vec_col, j, 0, vec_size);
    }
  }

  _mm_free(vec_col);
}
