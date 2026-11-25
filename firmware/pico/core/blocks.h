#ifndef BLOCKS_H
#define BLOCKS_H

#include <stdint.h>

int blocks_take(uint32_t completed, uint32_t *next, uint32_t *lost);

#endif