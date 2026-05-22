#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <time.h>

#include "csidh.h"
#include "classgroup.h"
#include "experiments.h"

typedef private_key GroupElement;

/* ---------- helpers ---------- */

/*
static void ge_zero(GroupElement *g) {
    memset(g->e, 0, sizeof(g->e));
}

static void ge_copy(GroupElement *dst, const GroupElement *src) {
    memcpy(dst->e, src->e, sizeof(dst->e));
}

static void ge_add(GroupElement *out, const GroupElement *a, const GroupElement *b) {
    for (int i = 0; i < NUM_PRIMES; i++) {
        int tmp = (int)a->e[i] + (int)b->e[i];
        out->e[i] = (int8_t)tmp;
    }
}

static void ge_sub(GroupElement *out, const GroupElement *a, const GroupElement *b) {
    for (int i = 0; i < NUM_PRIMES; i++) {
        int tmp = (int)a->e[i] - (int)b->e[i];
        out->e[i] = (int8_t)tmp;
    }
}

static int ge_equal(const GroupElement *a, const GroupElement *b) {
    return memcmp(a->e, b->e, sizeof(a->e)) == 0;
}

static int ge_in_bound(const GroupElement *g, int R) {
    for (int i = 0; i < NUM_PRIMES; i++) {
        if (g->e[i] < -R || g->e[i] > R) return 0;
    }
    return 1;
}

static int rand_in_range(int low, int high) {
    return low + rand() % (high - low + 1);
}

static void sample_bounded(GroupElement *g, int B) {
    for (int i = 0; i < NUM_PRIMES; i++) {
        g->e[i] = (int8_t)rand_in_range(-B, B);
    }
}

/* ---------- sharing ---------- */

/*
static void share_target(const GroupElement *target,
                         GroupElement *shares,
                         int n,
                         int B_share) {
    GroupElement sum, tmp;
    ge_zero(&sum);

    for (int i = 0; i < n - 1; i++) {
        sample_bounded(&shares[i], B_share);
        ge_add(&tmp, &sum, &shares[i]);
        ge_copy(&sum, &tmp);
    }

    ge_sub(&shares[n - 1], target, &sum);
}
*/
/* ---------- tests ---------- */
/*
static int all_prefix_valid(const GroupElement *shares, int n, int R) {
    GroupElement acc, tmp;
    ge_zero(&acc);

    for (int i = 0; i < n; i++) {
        ge_add(&tmp, &acc, &shares[i]);
        ge_copy(&acc, &tmp);

        if (!ge_in_bound(&acc, R)) return 0;

         //real backend test 
        public_key out;
        action(&out, &base, &acc);
    }
    return 1;
}

static int recombination_ok(const GroupElement *target,
                            const GroupElement *shares,
                            int n) {
    GroupElement acc, tmp;
    ge_zero(&acc);

    for (int i = 0; i < n; i++) {
        ge_add(&tmp, &acc, &shares[i]);
        ge_copy(&acc, &tmp);
    }

    return ge_equal(&acc, target);
}
*/
/* ---------- main experiment ---------- */
/*
void test_party_bounds(int B_target, int B_share, int R, int n_max, int trials) {
    srand((unsigned)time(NULL));

    printf("Testing party bounds\n");
    printf("B_target=%d B_share=%d R=%d n_max=%d trials=%d\n\n",
           B_target, B_share, R, n_max, trials);

    for (int n = 2; n <= n_max; n++) {
        int ok_prefix = 0;

        for (int t = 0; t < trials; t++) {
            GroupElement target;
            sample_bounded(&target, B_target);

            GroupElement *shares = malloc(n * sizeof(GroupElement));
            if (!shares) return;

            share_target(&target, shares, n, B_share);

            if (all_prefix_valid(shares, n, R) &&
                recombination_ok(&target, shares, n)) {
                ok_prefix++;
            }

            free(shares);
        }

        double rate = (double)ok_prefix / trials;

        printf("n=%2d  prefix_ok=%.3f\n", n, rate);
    }
}
*/


/* ---------- basic helpers ---------- */

static void ge_zero(GroupElement *g) {
    memset(g->e, 0, sizeof(g->e));
}

static void ge_copy(GroupElement *dst, const GroupElement *src) {
    memcpy(dst->e, src->e, sizeof(dst->e));
}

static void ge_add(GroupElement *out, const GroupElement *a, const GroupElement *b) {
    for (int i = 0; i < NUM_PRIMES; i++) {
        int tmp = (int)a->e[i] + (int)b->e[i];
        out->e[i] = (int8_t)tmp;
    }
}

static void ge_sub(GroupElement *out, const GroupElement *a, const GroupElement *b) {
    for (int i = 0; i < NUM_PRIMES; i++) {
        int tmp = (int)a->e[i] - (int)b->e[i];
        out->e[i] = (int8_t)tmp;
    }
}

static int ge_equal(const GroupElement *a, const GroupElement *b) {
    return memcmp(a->e, b->e, sizeof(a->e)) == 0;
}

static int ge_in_bound(const GroupElement *g, int B) {
    for (int i = 0; i < NUM_PRIMES; i++) {
        if (g->e[i] < -B || g->e[i] > B) return 0;
    }
    return 1;
}

static int rand_in_range(int low, int high) {
    return low + rand() % (high - low + 1);
}

/* sample uniformly coordinatewise in [-B, B] */
static void sample_bounded(GroupElement *g, int B) {
    for (int i = 0; i < NUM_PRIMES; i++) {
        g->e[i] = (int8_t)rand_in_range(-B, B);
    }
}

/* ---------- sharing ---------- */

/*
 * target = shares[0] + ... + shares[n-1]
 * first n-1 shares sampled in [-B_share, B_share]
 * last share set as residual
 */
static void share_target(
    const GroupElement *target,
    GroupElement *shares,
    int n,
    int B_share
) {
    GroupElement sum, tmp;
    ge_zero(&sum);

    for (int i = 0; i < n - 1; i++) {
        sample_bounded(&shares[i], B_share);
        ge_add(&tmp, &sum, &shares[i]);
        ge_copy(&sum, &tmp);
    }

    ge_sub(&shares[n - 1], target, &sum);
}

static int all_shares_in_bound(const GroupElement *shares, int n, int R) {
    for (int i = 0; i < n; i++) {
        if (!ge_in_bound(&shares[i], R)) return 0;
    }
    return 1;
}

/* checks s1, s1+s2, ..., s1+...+sn all remain in [-R,R] */
static int all_prefix_sums_in_bound(const GroupElement *shares, int n, int R) {
    GroupElement acc, tmp;
    ge_zero(&acc);

    for (int i = 0; i < n; i++) {
        ge_add(&tmp, &acc, &shares[i]);
        ge_copy(&acc, &tmp);
        if (!ge_in_bound(&acc, R)) return 0;
    }
    public_key out;
    action(&out, &base, &acc);
    return 1;
}

static int recombination_ok(const GroupElement *target, const GroupElement *shares, int n) {
    GroupElement acc, tmp;
    ge_zero(&acc);

    for (int i = 0; i < n; i++) {
        ge_add(&tmp, &acc, &shares[i]);
        ge_copy(&acc, &tmp);
    }

    return ge_equal(&acc, target);
}

/* ---------- experiment ---------- */

void test_party_bounds(int B_target, int B_share, int R, int n_max, int trials) {
    srand((unsigned)time(NULL));

    printf("Testing party bounds\n");
    printf("B_target = %d, B_share = %d, R = %d, n_max = %d, trials = %d\n\n",
           B_target, B_share, R, n_max, trials);

    int first_share_fail = -1;
    int first_prefix_fail = -1;
    int first_recombine_fail = -1;

    for (int n = 2; n <= n_max; n++) {
        int share_ok_count = 0;
        int prefix_ok_count = 0;
        int recombine_ok_count = 0;

        for (int t = 0; t < trials; t++) {
            GroupElement target;
            sample_bounded(&target, B_target);

            GroupElement *shares = malloc((size_t)n * sizeof(GroupElement));
            if (!shares) {
                printf("malloc failed\n");
                return;
            }

            share_target(&target, shares, n, B_share);

            int shares_ok = all_shares_in_bound(shares, n, R);
            int prefix_ok = all_prefix_sums_in_bound(shares, n, R);
            int rec_ok = recombination_ok(&target, shares, n);

            share_ok_count += shares_ok;
            prefix_ok_count += prefix_ok;
            recombine_ok_count += rec_ok;
            
            public_key out;
            action(&out, &base, &shares);
            free(shares);
        }

        double share_rate = (double)share_ok_count / trials;
        double prefix_rate = (double)prefix_ok_count / trials;
        double rec_rate = (double)recombine_ok_count / trials;

        printf("n=%2d  shares_ok=%.3f  prefix_ok=%.3f  recombine_ok=%.3f\n",
               n, share_rate, prefix_rate, rec_rate);

        if (first_share_fail == -1 && share_ok_count < trials)
            first_share_fail = n;
        if (first_prefix_fail == -1 && prefix_ok_count < trials)
            first_prefix_fail = n;
        if (first_recombine_fail == -1 && recombine_ok_count < trials)
            first_recombine_fail = n;
    }

    printf("\n");
    if (first_share_fail == -1) {
        printf("No share representability failure up to n=%d\n", n_max);
    } else {
        printf("First n with share representability failure: %d\n", first_share_fail);
    }

    if (first_prefix_fail == -1) {
        printf("No prefix-sum representability failure up to n=%d\n", n_max);
    } else {
        printf("First n with prefix-sum representability failure: %d\n", first_prefix_fail);
    }

    if (first_recombine_fail == -1) {
        printf("No recombination failure up to n=%d\n", n_max);
    } else {
        printf("First n with recombination failure: %d\n", first_recombine_fail);
    }
}