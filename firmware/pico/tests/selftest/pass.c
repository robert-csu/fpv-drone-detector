#include "../harness.h"

int main(void){
    CHECK(1+1 == 2);
    CHECK_EQ_INT(3,3);
    return harness_exit();
}