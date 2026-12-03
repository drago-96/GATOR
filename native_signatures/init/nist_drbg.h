/* Implementations shipping the NIST AES-CTR DRBG (MEDS, ALTEQ) need it seeded. */
void randombytes_init(unsigned char *entropy_input, unsigned char *personalization_string, int security_strength);

static void harness_init(void) {
    unsigned char entropy[48];
    for (int i = 0; i < 48; i++) entropy[i] = (unsigned char)i;
    randombytes_init(entropy, NULL, 256);
}
