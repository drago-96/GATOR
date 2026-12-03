// GATOR additions to the MEDS reference implementation; see meds_extensions.c.
#ifndef MEDS_EXTENSIONS_H
#define MEDS_EXTENSIONS_H

#include "matrixmod.h"

// Brings the M_r x M_c matrix M into reduced row echelon form in place and returns its
// rank. If pivot_cols is not NULL, pivot_cols[i] receives the pivot column of row i.
int pmod_mat_rref(pmod_mat_t *M, int M_r, int M_c, int *pivot_cols);

#endif
