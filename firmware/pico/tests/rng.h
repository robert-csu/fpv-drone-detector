#ifndef RNG_H
#define RNG_H

#include <stdint.h>

static uint32_t rng_state = 12345;

static inline uint32_t rng(void){
    rng_state ^= rng_state << 13;
    rng_state ^= rng_state >> 17;
    rng_state ^= rng_state << 5;
    return rng_state;
}

#endif