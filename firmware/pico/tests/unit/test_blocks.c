#include "../harness.h"
#include "../../core/blocks.h"

#include <stdint.h>

static void check(uint32_t completed, uint32_t next, int buffer, uint32_t next_after, uint32_t lost_after){
    uint32_t lost = 99;
    CHECK_EQ_INT(blocks_take(completed, &next, &lost), buffer);
    CHECK_EQ_INT(next, next_after);
    CHECK_EQ_INT(lost, lost_after);
}

int main(void){
    check(0, 0, -1, 0, 0);  // nothing yet
    check(1, 0, 0, 1, 0);   // first block is in buffer 0
    check(2, 1, 1, 2, 0);   // second in buffer 1
    check(5, 5, -1, 5, 0);  // all read
    check(3, 0, 0, 3, 2);   // blocks 0 and 1 lost, block 2 read
    check(4, 0, 1, 4, 3);   // block 3 is in buffer 1
    check(0, UINT32_MAX, 1, 0, 0);        // the counter wraps
    check(2, UINT32_MAX - 1, 1, 2, 3);    // lost across the wrap
    return harness_exit();
}
