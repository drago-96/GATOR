#ifndef ALTEQ_ACTION_WRAPPER_H_
#define ALTEQ_ACTION_WRAPPER_H_

#include "api.h"
#include <stdint.h>

void alteq_act_single(uint32_t *out, const uint32_t *columns, const uint32_t *atf);
void alteq_act_inv_single(uint32_t *out, const uint32_t *columns, const uint32_t *atf);
int alteq_compose_columns(uint32_t *out, const uint32_t *lhs, const uint32_t *rhs);
int alteq_canonicalize_column_factors(uint32_t *out, const uint32_t *factors, const uint8_t *inverted, int factor_count);
void alteq_columns_to_matrix(uint32_t *out, const uint32_t *columns);
int alteq_matrix_to_columns(uint32_t *out, const uint32_t *matrix);
void alteq_identity_columns(uint32_t *out);

#endif
