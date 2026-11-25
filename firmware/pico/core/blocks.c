#include "blocks.h"

int blocks_take(uint32_t completed, uint32_t *next, uint32_t *lost){
    uint32_t waiting = completed - *next;
    *lost = 0;
    if(waiting == 0){
        return -1;
    }
    if(waiting > 1){
        *lost = waiting - 1;
        *next = completed - 1;
    }
    int buffer = (int)(*next & 1u);
    (*next)++;
    return buffer;
}