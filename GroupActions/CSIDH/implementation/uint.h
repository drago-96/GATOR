#ifndef UINT_H
#define UINT_H

#include <stdbool.h>
#include <stdint.h>

#include "params.h"



extern const uint_p512 uint_1;

void uint_set(uint_p512 *x, uint64_t y);

bool uint_bit(uint_p512 const *x, uint64_t k);

bool uint_add3(uint_p512 *x, uint_p512 const *y, uint_p512 const *z); /* returns carry */
bool uint_sub3(uint_p512 *x, uint_p512 const *y, uint_p512 const *z); /* returns borrow */

void uint_mul3_64(uint_p512 *x, uint_p512 const *y, uint64_t z);
//extern const uint uint_1;

//void uint_set(uint *x, uint64_t y);

//bool uint_bit(uint const *x, uint64_t k);

//bool uint_add3(uint *x, uint const *y, uint const *z); // returns carry 
//bool uint_sub3(uint *x, uint const *y, uint const *z); // returns borrow 

//void uint_mul3_64(uint *x, uint const *y, uint64_t z);

#endif
