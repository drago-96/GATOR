/*
 * Common timing harness for signature schemes implementing the NIST API
 * (crypto_sign_keypair / crypto_sign / crypto_sign_open, see api.h).
 *
 * It is compiled together with the sources of one native scheme (see
 * run_native_benchmarks.py) and prints a single CSV line with sizes and
 * timings, so that the native schemes can be benchmarked on the same machine
 * as GATOR.
 *
 * Usage: bench_nist_sign [iterations] [message_length]
 */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "api.h"

#if defined(__x86_64__) || defined(__i386__)
#include <x86intrin.h>
#define HAVE_TSC 1
static uint64_t cycles_now(void) { return __rdtsc(); }
#else
#define HAVE_TSC 0
static uint64_t cycles_now(void) { return 0; }
#endif

/* Per-scheme RNG seeding: HARNESS_INIT_HEADER names a header defining
 * `static void harness_init(void)` (see init/). */
#ifdef HARNESS_INIT_HEADER
#include HARNESS_INIT_HEADER
#else
static void harness_init(void) {}
#endif

/* Type of the length out-parameters of crypto_sign / crypto_sign_open: most
 * implementations use unsigned long long, ALTEQ uses uint64_t. */
#ifndef HARNESS_SMLEN_T
#define HARNESS_SMLEN_T unsigned long long
#endif

#ifndef CRYPTO_ALGNAME
#define CRYPTO_ALGNAME "unknown"
#endif

static double now_ms(void) {
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return t.tv_sec * 1e3 + t.tv_nsec / 1e6;
}

static int cmp_double(const void *a, const void *b) {
    double x = *(const double *)a, y = *(const double *)b;
    return (x > y) - (x < y);
}

static double mean(const double *v, int n) {
    double s = 0;
    for (int i = 0; i < n; i++) s += v[i];
    return s / n;
}

static double median(double *v, int n) {
    qsort(v, n, sizeof(double), cmp_double);
    return n % 2 ? v[n / 2] : (v[n / 2 - 1] + v[n / 2]) / 2;
}

int main(int argc, char **argv) {
    int iterations = argc > 1 ? atoi(argv[1]) : 100;
    unsigned long long mlen = argc > 2 ? strtoull(argv[2], NULL, 10) : 32;
    if (iterations <= 0) return 2;

    harness_init();

    unsigned char *pk = malloc(CRYPTO_PUBLICKEYBYTES);
    unsigned char *sk = malloc(CRYPTO_SECRETKEYBYTES);
    unsigned char *m = malloc(mlen);
    unsigned char *m2 = malloc(mlen + CRYPTO_BYTES);
    unsigned char *sm = malloc(mlen + CRYPTO_BYTES);
    double *t_kg = malloc(sizeof(double) * iterations);
    double *t_sign = malloc(sizeof(double) * iterations);
    double *t_vrfy = malloc(sizeof(double) * iterations);
    double *c_sign = malloc(sizeof(double) * iterations);
    double sig_bytes_sum = 0;
    if (!pk || !sk || !m || !m2 || !sm || !t_kg || !t_sign || !t_vrfy || !c_sign) return 3;

    for (int it = 0; it < iterations; it++) {
        for (unsigned long long i = 0; i < mlen; i++) m[i] = (unsigned char)(i + it);
        HARNESS_SMLEN_T smlen = 0, m2len = 0;

        double a = now_ms();
        if (crypto_sign_keypair(pk, sk) != 0) { fprintf(stderr, "keypair failed\n"); return 4; }
        t_kg[it] = now_ms() - a;

        uint64_t c0 = cycles_now();
        a = now_ms();
        if (crypto_sign(sm, &smlen, m, mlen, sk) != 0) { fprintf(stderr, "sign failed\n"); return 5; }
        t_sign[it] = now_ms() - a;
        c_sign[it] = (double)(cycles_now() - c0);
        sig_bytes_sum += (double)(smlen - mlen);

        a = now_ms();
        if (crypto_sign_open(m2, &m2len, sm, smlen, pk) != 0 || m2len != mlen || memcmp(m, m2, mlen) != 0) {
            fprintf(stderr, "verification failed\n");
            return 6;
        }
        t_vrfy[it] = now_ms() - a;
    }

    /* scheme,iterations,mlen,pk_bytes,sk_bytes,sig_bytes_max,sig_bytes_mean,
       keygen_ms_mean,keygen_ms_median,sign_ms_mean,sign_ms_median,
       verify_ms_mean,verify_ms_median,sign_tsc_cycles_median */
    printf("%s,%d,%llu,%d,%d,%d,%.1f,%.4f,%.4f,%.4f,%.4f,%.4f,%.4f,%.0f\n",
           CRYPTO_ALGNAME, iterations, mlen,
           (int)CRYPTO_PUBLICKEYBYTES, (int)CRYPTO_SECRETKEYBYTES, (int)CRYPTO_BYTES,
           sig_bytes_sum / iterations,
           mean(t_kg, iterations), median(t_kg, iterations),
           mean(t_sign, iterations), median(t_sign, iterations),
           mean(t_vrfy, iterations), median(t_vrfy, iterations),
           HAVE_TSC ? median(c_sign, iterations) : -1.0);
    return 0;
}
