/* LESS keeps its CSPRNG state in a global that must be seeded before use. */
#include "rng.h"

static void harness_init(void) {
    unsigned char seed[32];
    for (int i = 0; i < 32; i++) seed[i] = (unsigned char)i;
    initialize_csprng(&platform_csprng_state, seed, sizeof seed);
}
