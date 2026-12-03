/* GATOR stand-in for XKCP's SimpleFIPS202.h. CSI-FiSh's parameters.h includes it for
 * SHAKE128 (its HASH, TREEHASH and EXPAND macros). Instead of building XKCP's
 * libkeccak.a, this header computes the same function, SHAKE128 (FIPS 202), with
 * OpenSSL. Of the CSI-FiSh files GATOR compiles, only classgroup.c uses it
 * (EXPAND in sample_mod_cn_with_seed). Same prototype as XKCP's SHAKE128. */
#ifndef GATOR_XKCP_SIMPLEFIPS202_SHIM_H
#define GATOR_XKCP_SIMPLEFIPS202_SHIM_H

#include <stddef.h>
#include <stdlib.h>

#include <openssl/evp.h>

static inline int SHAKE128(unsigned char *output, size_t outputByteLen,
                           const unsigned char *input, size_t inputByteLen)
{
    EVP_MD_CTX *ctx = EVP_MD_CTX_new();
    int ok = ctx != NULL
        && EVP_DigestInit_ex(ctx, EVP_shake128(), NULL) == 1
        && EVP_DigestUpdate(ctx, input, inputByteLen) == 1
        && EVP_DigestFinalXOF(ctx, output, outputByteLen) == 1;
    EVP_MD_CTX_free(ctx);
    if (!ok)
        abort(); /* XKCP's SHAKE128 does not fail; neither may this one */
    return 0;
}

#endif
