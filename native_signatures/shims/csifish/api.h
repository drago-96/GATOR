/* NIST signature API for CSI-FiSh (github.com/KULeuven-COSIC/CSI-FiSh), so it
 * can be timed with bench_nist_sign.c. Sizes come from CSI-FiSh's own macros
 * for the parameter set selected in parameters.h (without MERKLEIZE_PK the
 * signature has the fixed length SIG_BYTES). */
#ifndef CSIFISH_NIST_API_H
#define CSIFISH_NIST_API_H

#include "csifish.h"

#define CRYPTO_PUBLICKEYBYTES PK_BYTES
#define CRYPTO_SECRETKEYBYTES SK_BYTES
#define CRYPTO_BYTES SIG_BYTES
#define CRYPTO_ALGNAME "CSI-FiSh"

int crypto_sign_keypair(unsigned char *pk, unsigned char *sk);
int crypto_sign(unsigned char *sm, unsigned long long *smlen,
                const unsigned char *m, unsigned long long mlen, const unsigned char *sk);
int crypto_sign_open(unsigned char *m, unsigned long long *mlen,
                     const unsigned char *sm, unsigned long long smlen, const unsigned char *pk);

#endif
