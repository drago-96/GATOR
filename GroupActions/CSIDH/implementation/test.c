#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include "csifish.h"
#include "stdint.h"
#include <time.h>
#include <string.h>
#include "csidh.h"
#include "classgroup.h"
#include "fp.h"
#include "experiments.h"


#define KEYS 1
#define SIGNATURES_PER_KEY 100



#define TIC
#define TOC(A)

typedef private_key GroupElement;

/*
void ge_compose(GroupElement *out, const GroupElement *a, const GroupElement *b) {
    for (int i = 0; i < NUM_PRIMES; i++) {
        int tmp = (int)a->e[i] + (int)b->e[i];
        if (tmp < -128 || tmp > 127) {
            printf("compose overflow before reduction at index %d\n", i);
            return;
        }
        out->e[i] = (int8_t)tmp;
    }
}

void ge_inverse(GroupElement *out, const GroupElement *a) {
    for (int i = 0; i < NUM_PRIMES; i++) {
        int tmp = -(int)a->e[i];
        if (tmp < -128 || tmp > 127) {
            printf("inverse overflow at index %d\n", i);
            return;
        }
        out->e[i] = (int8_t)tmp;
    }
}

void ge_identity(GroupElement *g) {
    memset(g->e, 0, sizeof(g->e));
}
static int curve_equal(const public_key *a, const public_key *b) {
    return memcmp(a, b, sizeof(public_key)) == 0;
}

void test_compose_with_reduction(void) {
    init_classgroup();

    GroupElement g, h, gh;
    sample_from_classgroup(g.e);
    sample_from_classgroup(h.e);

    ge_compose(&gh, &g, &h);

    public_key E0 = base;
    public_key E_left, E_right, tmp;

    action(&E_left, &E0, &gh);

    action(&tmp, &E0, &h);
    action(&E_right, &tmp, &g);

    printf("compose+reduce test: %s\n",
           curve_equal(&E_left, &E_right) ? "OK" : "FAIL");

    clear_classgroup();
}
*/


static double now() {
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return t.tv_sec + t.tv_nsec * 1e-9;
}




static double now_sec(void) {
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (double)t.tv_sec + 1e-9 * (double)t.tv_nsec;
}

static void invert_private_key(private_key *out, const private_key *in) {
    for (size_t i = 0; i < NUM_PRIMES; i++) {
        out->e[i] = -in->e[i];
    }
}

int main(){

	//test_group_action();
	//init_classgroup();

    //GroupElement target;
    //sample_from_classgroup(target.e);

    //clear_classgroup();

    //test_secret_sharing(&target, 10000);
	//test_compose_with_reduction();

	/*
	works well for B_target = 4, B_share = 2, R = 50, n_max = 30, trials = 200
	*/
//	init_classgroup();
	/*test_party_bounds(
        2,    // B_target
        1,    // B_share
        40,    // R
        30,   // n_max
        10   // trials per n
    );*/
	
	init_classgroup();
	const int N = 30;

    private_key g[N];
	private_key g_inv[N];
    public_key E;

    // sample elements
    for (int i = 0; i < N; i++) {
        csidh_private(&g[i]);
		invert_private_key(&g_inv[i], &g[i]);
    }

    // start from base curve
    E = base;
	private_key s;
	csidh_private(&s);
	csidh(&E, &base, &s);

    double total = 0.0;

    for (int i = 0; i < N; i++) {
        public_key out;

        double t0 = now();
        csidh(&out, &E, &g[i]);
        double t1 = now();
        E = out;
        double dt = t1 - t0;
        total += dt;
		printf("E%d: %.6f s\n", i + 1, dt);
    }

    printf("total: %.6f s\n", total);
    printf("avg: %.6f s\n", total / N);

	printf("\n---inverse---\n\n");
	total = 0;
	for (int i = 0; i < N; i++) {
        public_key out;

        double t0 = now();
        csidh(&out, &E, &g_inv[i]);
        double t1 = now();

        E = out;
        double dt = t1 - t0;
        total += dt;
		printf("E%d: %.6f s\n", i + 1, dt);
    }

    printf("total: %.6f s\n", total);
    printf("avg: %.6f s\n", total / N);


	clear_classgroup();

	return 0;
	/*
	clock_t t0;
	unsigned char *pk = aligned_alloc(64,PK_BYTES);
	//unsigned char *sk = aligned_alloc(64,SK_BYTES);
	unsigned char *sk = malloc(SK_BYTES);

	printf("pk bytes : %ld\n", (long) PK_BYTES );
	printf("sk bytes : %ld\n", (long) SK_BYTES );

	unsigned char message[1];
	message[0] = 42;
	unsigned char sig[SIG_BYTES+1];
	uint64_t sig_len;


	double keygenTime = 0;
	double signTime = 0;
	double verifyTime = 0;
	uint64_t keygenCycles = 0;
	uint64_t signCycles = 0;
	uint64_t verifyCycles = 0;
	uint64_t sig_size = 0;
	uint64_t sig_size_max = 0;
	uint64_t sig_size_min = 10000000;
	uint64_t t;

	for(int i=0 ; i<KEYS; i++){
		printf("keygen #%d \n", i);
		t0 = clock();
		//t = rdtsc();
		t = 0;
		csifish_keygen(pk,sk);
		//keygenCycles += rdtsc()-t;
		keygenCycles += 0-t;
		keygenTime += 1000. * (clock() - t0) / CLOCKS_PER_SEC;

		for(int j=0; j<SIGNATURES_PER_KEY; j++){
			printf("signature #%d for key %d \n", j , i );

			t0 = clock();
			//t = rdtsc();
			t = 0;
			csifish_sign(sk,message,1,sig,&sig_len);
			//signCycles += rdtsc()-t;
			signCycles += 0-t;
			signTime += 1000. * (clock() - t0) / CLOCKS_PER_SEC;
			sig_size += sig_len;

			sig_size_max = ( sig_len > sig_size_max ? sig_len : sig_size_max );
			sig_size_min = ( sig_len > sig_size_min ? sig_size_min : sig_len );

			sig[sig_len] = 0;

			t0 = clock();
			//t = rdtsc();
			t = 0;
			int ver = csifish_verify(pk,message,1,sig, sig_len);
			//verifyCycles += rdtsc()-t;
			verifyCycles += 0-t;
			verifyTime += 1000. * (clock() - t0) / CLOCKS_PER_SEC;

			if(ver <0){
				printf("Signature invalid! \n");
			}

		}
	}

	printf("average sig bytes: %ld\n", sig_size/KEYS/SIGNATURES_PER_KEY); 
	printf("maximum sig bytes: %ld\n", sig_size_max); 
	printf("minimum sig bytes: %ld\n\n", sig_size_min); 

	printf("keygen cycles :       %lu \n", keygenCycles/KEYS );
	printf("signing cycles :      %lu \n", signCycles/KEYS/SIGNATURES_PER_KEY );
	printf("verification cycles : %lu \n\n", verifyCycles/KEYS/SIGNATURES_PER_KEY );

	printf("keygen time :       %lf ms \n", keygenTime/KEYS );
	printf("signing time :      %lf ms \n", signTime/KEYS/SIGNATURES_PER_KEY );
	printf("verification time : %lf ms \n", verifyTime/KEYS/SIGNATURES_PER_KEY );

	free(pk);
	free(sk);
	*/
}