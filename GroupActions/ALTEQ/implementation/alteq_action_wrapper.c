#include "alteq_action_wrapper.h"

#include "atf.h"
#include "matrix.h"
#include "vec_sizes.h"

#include <mm_malloc.h>
#include <string.h>

static void vectorize(uint32_t *out, const uint32_t *in, int len, int vec_size)
{
  int i, r;
  for (i = 0; i < len; i++)
    for (r = 0; r < vec_size; r++)
      out[i * vec_size + r] = in[i];
}

static void devectorize(uint32_t *out, const uint32_t *in, int len, int vec_size)
{
  int i;
  for (i = 0; i < len; i++)
    out[i] = in[i * vec_size] >= PRIME ? in[i * vec_size] - PRIME : in[i * vec_size];
}

void alteq_identity_columns(uint32_t *out)
{
  int i, j;
  memset(out, 0, sizeof(uint32_t) * N * N);
  for (j = 0; j < N; j++)
    for (i = 0; i < N; i++)
      out[j * N + i] = (i == j);
}

void alteq_act_single(uint32_t *out, const uint32_t *columns, const uint32_t *atf)
{
  uint32_t *vec_atf = (uint32_t *)_mm_malloc(sizeof(uint32_t) * LEN * NB32_VEC_ROUND, 64);
  uint32_t *vec_cols = (uint32_t *)_mm_malloc(sizeof(uint32_t) * N * N * NB32_VEC_ROUND, 64);

  vectorize(vec_atf, atf, LEN, NB32_VEC_ROUND);
  vectorize(vec_cols, columns, N * N, NB32_VEC_ROUND);

  actingOnATFS(vec_atf, vec_atf, vec_cols);
  memcpy(out, vec_atf, sizeof(uint32_t) * LEN);

  _mm_free(vec_atf);
  _mm_free(vec_cols);
}

void alteq_act_inv_single(uint32_t *out, const uint32_t *columns, const uint32_t *atf)
{
  uint32_t *vec_atf = (uint32_t *)_mm_malloc(sizeof(uint32_t) * LEN * VEC32_SIZE, 64);
  uint32_t *vec_cols = (uint32_t *)_mm_malloc(sizeof(uint32_t) * N * N * VEC32_SIZE, 64);

  vectorize(vec_atf, atf, LEN, VEC32_SIZE);
  vectorize(vec_cols, columns, N * N, VEC32_SIZE);

  invertingOnATFS(out, vec_atf, vec_cols, 1, VEC32_SIZE);

  _mm_free(vec_atf);
  _mm_free(vec_cols);
}

int alteq_matrix_to_columns(uint32_t *out, const uint32_t *matrix)
{
  uint32_t *vec_matrix = (uint32_t *)_mm_malloc(sizeof(uint32_t) * N * N * NB32_VEC_K, 64);
  int ok;

  vectorize(vec_matrix, matrix, N * N, NB32_VEC_K);
  ok = columnsDecomposition(vec_matrix, NB32_VEC_K, 1);
  if (ok)
    devectorize(out, vec_matrix, N * N, NB32_VEC_K);

  _mm_free(vec_matrix);
  return ok;
}

void alteq_columns_to_matrix(uint32_t *out, const uint32_t *columns)
{
  uint32_t *identity = (uint32_t *)_mm_malloc(sizeof(uint32_t) * N * N, 64);
  uint32_t *vec_columns = (uint32_t *)_mm_malloc(sizeof(uint32_t) * N * N * NB32_VEC_K, 64);
  uint32_t *vec_identity = (uint32_t *)_mm_malloc(sizeof(uint32_t) * N * N * NB32_VEC_K, 64);
  uint32_t *vec_matrix = (uint32_t *)_mm_malloc(sizeof(uint32_t) * N * N * NB32_VEC_K, 64);

  alteq_identity_columns(identity);
  vectorize(vec_columns, columns, N * N, NB32_VEC_K);
  vectorize(vec_identity, identity, N * N, NB32_VEC_K);
  columnsMatrix(vec_matrix, vec_columns, vec_identity, NB32_VEC_K);
  devectorize(out, vec_matrix, N * N, NB32_VEC_K);

  _mm_free(identity);
  _mm_free(vec_columns);
  _mm_free(vec_identity);
  _mm_free(vec_matrix);
}

int alteq_compose_columns(uint32_t *out, const uint32_t *lhs, const uint32_t *rhs)
{
  uint32_t *vec_lhs = (uint32_t *)_mm_malloc(sizeof(uint32_t) * N * N * NB32_VEC_K, 64);
  uint32_t *vec_rhs = (uint32_t *)_mm_malloc(sizeof(uint32_t) * N * N * NB32_VEC_K, 64);
  uint32_t *vec_matrix = (uint32_t *)_mm_malloc(sizeof(uint32_t) * N * N * NB32_VEC_K, 64);
  int ok;

  vectorize(vec_lhs, lhs, N * N, NB32_VEC_K);
  vectorize(vec_rhs, rhs, N * N, NB32_VEC_K);
  columnsMatrix(vec_matrix, vec_lhs, vec_rhs, NB32_VEC_K);
  ok = columnsDecomposition(vec_matrix, NB32_VEC_K, 1);
  if (ok)
    devectorize(out, vec_matrix, N * N, NB32_VEC_K);

  _mm_free(vec_lhs);
  _mm_free(vec_rhs);
  _mm_free(vec_matrix);
  return ok;
}

int alteq_canonicalize_column_factors(uint32_t *out, const uint32_t *factors, const uint8_t *inverted, int factor_count)
{
  uint32_t *identity = (uint32_t *)_mm_malloc(sizeof(uint32_t) * N * N, 64);
  uint32_t *vec_matrix = (uint32_t *)_mm_malloc(sizeof(uint32_t) * N * N * NB32_VEC_K, 64);
  uint32_t *vec_factor = (uint32_t *)_mm_malloc(sizeof(uint32_t) * N * N * NB32_VEC_K, 64);
  int ok, i;

  if (factor_count == 0) {
    alteq_identity_columns(out);
    _mm_free(identity);
    _mm_free(vec_matrix);
    _mm_free(vec_factor);
    return 1;
  }

  alteq_identity_columns(identity);
  vectorize(vec_matrix, identity, N * N, NB32_VEC_K);

  for (i = 0; i < factor_count; i++) {
    vectorize(vec_factor, factors + i * N * N, N * N, NB32_VEC_K);
    matrixMulColumnsRight(vec_matrix, vec_factor, inverted[i] != 0, NB32_VEC_K);
  }

  ok = columnsDecomposition(vec_matrix, NB32_VEC_K, 1);
  if (ok)
    devectorize(out, vec_matrix, N * N, NB32_VEC_K);

  _mm_free(identity);
  _mm_free(vec_matrix);
  _mm_free(vec_factor);
  return ok;
}
