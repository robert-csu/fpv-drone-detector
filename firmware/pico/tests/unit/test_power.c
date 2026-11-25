#include "../harness.h"
#include "../power.h"

static long mdb(double dbm){
    return lround(dbm * 1000.0);
}

static void test_equal_powers_add_three_db(void){
    CHECK_NEAR(mdb(add_dbm(-40.0, -40.0)), -36990, 1);
}

static void test_a_signal_10_db_below_adds_a_little(void){
    CHECK_NEAR(mdb(add_dbm(-40.0, -50.0)), -39586, 1);
}

static void test_order_does_not_matter(void){
    CHECK_EQ_INT(mdb(add_dbm(-35.0, -52.0)), mdb(add_dbm(-52.0, -35.0)));
}

static void test_a_very_weak_signal_changes_nothing(void){
    CHECK_NEAR(mdb(add_dbm(-52.4, -120.0)), -52400, 1);
}

static void test_counts(void){
    CHECK_EQ_INT(add_counts(856, 856), 971);
    CHECK_EQ_INT(add_counts(1714, 856), 1715);
    CHECK_EQ_INT(add_counts(856, 0), 856);
    CHECK_EQ_INT(add_counts(0, 856), 856);
    CHECK_EQ_INT(add_counts(4095, 4095), 4095);
}

int main(void){
    test_equal_powers_add_three_db();
    test_a_signal_10_db_below_adds_a_little();
    test_order_does_not_matter();
    test_a_very_weak_signal_changes_nothing();
    test_counts();
    return harness_exit();
}
