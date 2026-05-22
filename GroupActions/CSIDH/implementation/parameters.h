#ifndef PARAMETERS_H
#define PARAMETERS_H value

//#define MERKLEIZE_PK

#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include <openssl/sha.h>

//#define PK_TREE_DEPTH 18
//#define ROUNDS 6
//#define HASHES (1<<14)

//#define PK_TREE_DEPTH 15
//#define ROUNDS 7
//#define HASHES (1<<16)

//#define PK_TREE_DEPTH 12
//#define ROUNDS 9
//#define HASHES (1<<11)

//#define PK_TREE_DEPTH 10
//#define ROUNDS 11
//#define HASHES (1<<7)

#define PK_TREE_DEPTH 8
#define ROUNDS 13
#define HASHES (1<<11)

//#define PK_TREE_DEPTH 6
//#define ROUNDS 16
//#define HASHES (1<<16)

//#define PK_TREE_DEPTH 4
//#define ROUNDS 23
//#define HASHES (1 << 13)

//#define PK_TREE_DEPTH 3
//#define ROUNDS 28
//#define HASHES (1 << 16)

//#define PK_TREE_DEPTH 2
//#define ROUNDS 38
//#define HASHES (1 << 14)

//#define PK_TREE_DEPTH 1
//#define ROUNDS 56
//#define HASHES (1<<16)

#define PKS (1<<PK_TREE_DEPTH)

#define HASH_BYTES 32
#define SEED_BYTES 16

static inline void expand_sha256_counter(
    const unsigned char *data,
    size_t len,
    unsigned char *out,
    size_t outlen
) {
    unsigned char digest[SHA256_DIGEST_LENGTH];
    unsigned char *buf = malloc(len + 4);
    size_t produced = 0;
    uint32_t counter = 0;

    if (buf == NULL) {
        abort();
    }

    memcpy(buf, data, len);

    while (produced < outlen) {
        buf[len] = (unsigned char)((counter >> 24) & 0xff);
        buf[len + 1] = (unsigned char)((counter >> 16) & 0xff);
        buf[len + 2] = (unsigned char)((counter >> 8) & 0xff);
        buf[len + 3] = (unsigned char)(counter & 0xff);

        SHA256(buf, len + 4, digest);

        size_t remaining = outlen - produced;
        size_t chunk = remaining < SHA256_DIGEST_LENGTH ? remaining : SHA256_DIGEST_LENGTH;
        memcpy(out + produced, digest, chunk);
        produced += chunk;
        counter++;
    }

    free(buf);
}

#define HASH(data,len,out) expand_sha256_counter(data, len, out, HASH_BYTES)
#define TREEHASH(data,len,out) expand_sha256_counter(data, len, out, SEED_BYTES)
#define EXPAND(data,len,out,outlen) expand_sha256_counter(data, len, out, outlen)

#endif
