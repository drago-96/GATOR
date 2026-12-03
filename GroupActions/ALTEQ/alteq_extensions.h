/* GATOR additions to the ALTEQ reference implementation; see alteq_extensions.c. */
#ifndef ALTEQ_EXTENSIONS_H_
#define ALTEQ_EXTENSIONS_H_

#include <stdint.h>

void invertingOnATFS(uint32_t *atf_out, const uint32_t *atf_in, const uint32_t *columns, int nb_atf, int vec_size);
void actingOnATFS_n(uint32_t *atf_out, const uint32_t *atf_in, const uint32_t *columns, int nb_atf, int vec_size);
void matrixMulColumnsRight(uint32_t *mat, const uint32_t *cols, const int inverse, const int vec_size);

#endif
