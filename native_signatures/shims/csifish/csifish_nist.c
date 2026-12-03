/* NIST signature API on top of CSI-FiSh's csifish_keygen/sign/verify.
 * Signed message = signature || message. */
#include <stdint.h>
#include <string.h>

#include "api.h"

#ifdef MERKLEIZE_PK
#error "variable-length (Merkle) signatures are not supported by this wrapper"
#endif

int crypto_sign_keypair(unsigned char *pk, unsigned char *sk) {
    csifish_keygen(pk, sk);
    return 0;
}

int crypto_sign(unsigned char *sm, unsigned long long *smlen,
                const unsigned char *m, unsigned long long mlen, const unsigned char *sk) {
    uint64_t sig_len = 0;
    csifish_sign(sk, m, (uint64_t)mlen, sm, &sig_len);
    memmove(sm + sig_len, m, mlen);
    *smlen = sig_len + mlen;
    return 0;
}

int crypto_sign_open(unsigned char *m, unsigned long long *mlen,
                     const unsigned char *sm, unsigned long long smlen, const unsigned char *pk) {
    if (smlen < SIG_BYTES) return -1;
    *mlen = smlen - SIG_BYTES;
    /* csifish_verify returns 1 if valid and -1 otherwise */
    if (csifish_verify(pk, sm + SIG_BYTES, *mlen, sm, SIG_BYTES) != 1) return -1;
    memmove(m, sm + SIG_BYTES, *mlen);
    return 0;
}
