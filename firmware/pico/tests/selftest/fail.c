#include "../harness.h"

int main(void)
{
    CHECK(1 + 1 == 3);
    CHECK_EQ_INT(2, 5);
    CHECK(1 == 1);
    return harness_exit();
}