#include <stdio.h>
#include <string.h>
#include "csidh.h"
#include "classgroup.h"
#include "fp.h"

// helper: compare curves
int curve_equal(public_key *a, public_key *b) {
    return memcmp(a, b, sizeof(public_key)) == 0;
}

void test_group_action() {
    printf("=== Testing CSIDH group action ===\n");

    init_classgroup();

    // sample two group elements
    private_key g, h;
    sample_from_classgroup(g.e);
    sample_from_classgroup(h.e);

    // base curve
    public_key E0 = base;

    // compute g * E0
    public_key E1;
    action(&E1, &E0, &g);

    // compute h * E1
    public_key E2;
    action(&E2, &E1, &h);

    // compute (h ∘ g) * E0 via sequential action
    public_key E2_alt;
    action(&E2_alt, &E0, &g);
    action(&E2_alt, &E2_alt, &h);

    printf("composition test: %s\n",
        curve_equal(&E2, &E2_alt) ? "OK" : "FAIL");

    // test inverse: (-g) * (g * E0) = E0
    private_key g_inv = g;
    for (int i = 0; i < NUM_PRIMES; i++) {
        g_inv.e[i] = -g_inv.e[i];
    }

    public_key E_back;
    action(&E_back, &E1, &g_inv);

    printf("inverse test: %s\n",
        curve_equal(&E_back, &E0) ? "OK" : "FAIL");

    // identity test (zero vector)
    private_key id = {0};

    public_key E_id;
    action(&E_id, &E0, &id);

    printf("identity test: %s\n",
        curve_equal(&E_id, &E0) ? "OK" : "FAIL");

    clear_classgroup();
}

int main() {
    test_group_action();
    return 0;
}