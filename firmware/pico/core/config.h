#ifndef CONFIG_H
#define CONFIG_H

/*
ADC conversion: deci-dBm = counts * NUM / DEN + OFFSET
    Derived from: P_dBm = V / 0.0309 - 74.7, V = counts * 3.3 / 4095
    deci-dBm per count = 3.3 / 4095 / 0.0309 * 10 = 0.26079
ESTIMATE FROM DATASHEET | CHECK TESTING.md
*/

#define ADC_MAX_COUNTS 4095
#define CAL_DBM10_PER_COUNT_NUM 26079
#define CAL_DBM10_PER_COUNT_DEN 100000
#define CAL_DBM10_OFFSET (-747)

#define BLOCK_SAMPLES 2500 // samples per channel (250 ksps * 10 ms)
#define WINDOW_BLOCKS 10 // number of blocks in window (100 ms)

#define ALERT_LEVEL_DBM10 (-300) // alert level in deci-dBm: TBD real fit/recording
#define CONFIRM_WINDOWS 30 // 3 seconds of consecutive qualifying windows

#define SLOPE_WINDOWS 50
#define MIN_DETECT_DBM10 (-500) // -50 dBm: TBD real fit
#define SLOPE_MIN_MDB_PER_S 150 // minimum rise: TBD real fit

#define GAP_MAX_PERMILLE 50 // largest gap that still counts as continuous
#define DUTY_THRESHOLD_COUNTS 900 // samples above this are "on"
#endif