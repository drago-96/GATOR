#ifndef ATF_H_
#define ATF_H_

#include "api.h"
#include "field.h"
#include<mm_malloc.h>

extern void invertingOnATF(uint32_t *atf_out, const uint32_t *atf_in, const uint32_t *columns);
extern void invertingOnATFS(uint32_t *atf_out, const uint32_t *atf_in, const uint32_t *columns, int nb_atf, int vec_size);
extern void actingOnATFS(uint32_t *atf_out, const uint32_t *atf_in, const uint32_t *columns);
extern void actingOnATFS_n(uint32_t *atf_out, const uint32_t *atf_in, const uint32_t *columns, int nb_atf, int vec_size);

#endif
