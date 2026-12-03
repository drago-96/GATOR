// GATOR addition to the MEDS reference implementation (not in upstream MEDS):
// reduced row echelon form with pivot columns, used by GroupActions/MEDS/MEDSAction.cpp
// to bring set elements (generator matrices) into a canonical form. Variable time
// (unlike upstream's pmod_mat_syst_ct). Compiled into the MEDS core next to the
// upstream sources (cmake/NativeCores.cmake).

#include "meds_extensions.h"

#include <stdint.h>

static void swap_rows(pmod_mat_t *M, int M_r, int M_c, int r1, int r2)
{
  if (r1 == r2)
    return;

  for (int c = 0; c < M_c; c++)
  {
    uint64_t tmp = pmod_mat_entry(M, M_r, M_c, r1, c);
    uint64_t val = pmod_mat_entry(M, M_r, M_c, r2, c);

    pmod_mat_set_entry(M, M_r, M_c, r1, c, val);
    pmod_mat_set_entry(M, M_r, M_c, r2, c, tmp);
  }
}

int pmod_mat_rref(
    pmod_mat_t *M,
    int M_r,
    int M_c,
    int *pivot_cols
) {
    int r = 0;

    for (int c = 0; c < M_c && r < M_r; c++) {
        int piv = -1;

        for (int i = r; i < M_r; i++) {
            if (pmod_mat_entry(M, M_r, M_c, i, c) != 0) {
                piv = i;
                break;
            }
        }

        if (piv == -1) {
            continue;
        }

        swap_rows(M, M_r, M_c, r, piv);

        uint64_t pivot = pmod_mat_entry(M, M_r, M_c, r, c);
        uint64_t inv = GF_inv(pivot);

        for (int j = c; j < M_c; j++) {
            uint64_t x = pmod_mat_entry(M, M_r, M_c, r, j);
            pmod_mat_set_entry(M, M_r, M_c, r, j, (x * inv) % MEDS_p);
        }

        for (int i = 0; i < M_r; i++) {
            if (i == r) continue;

            uint64_t factor = pmod_mat_entry(M, M_r, M_c, i, c);
            if (factor == 0) continue;

            for (int j = c; j < M_c; j++) {
                uint64_t a = pmod_mat_entry(M, M_r, M_c, i, j);
                uint64_t b = pmod_mat_entry(M, M_r, M_c, r, j);

                int64_t val = (int64_t)a - (int64_t)((b * factor) % MEDS_p);
                val += MEDS_p * (val < 0);

                pmod_mat_set_entry(M, M_r, M_c, i, j, (uint64_t)val);
            }
        }

        if (pivot_cols != NULL) {
            pivot_cols[r] = c;
        }

        r++;
    }

    return r; // rank
}
