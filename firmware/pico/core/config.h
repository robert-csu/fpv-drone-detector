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
#define MISS_PENALTY 3 // a window that does not qualify takes this much off the count: TBD

#define SLOPE_WINDOWS 50
#define MIN_DETECT_DBM10 (-500) // -50 dBm: TBD real fit
#define SLOPE_MIN_MDB_PER_S 150 // minimum rise: TBD real fit

#define GAP_MAX_PERMILLE 50 // largest gap that still counts as continuous
#define GAP_MAX_RISING_PERMILLE 250 // looser gate for a rising signal (75% duty): TBD
#define DUTY_THRESHOLD_COUNTS 900 // samples above this are "on"

#define BASELINE_WARMUP_WINDOWS 10       // 1 s of windows to initialize the ambient estimate: TBD
#define BASELINE_UP_MDB_PER_WINDOW 2     // rises at most 1.2 dB per minute: TBD
#define BASELINE_DOWN_MDB_PER_WINDOW 100 // falls at most 1 dB per second: TBD
#define MIN_DETECT_MARGIN_DBM10 24 // trend rule floor: baseline + 2.4 dB: TBD
#define DUTY_MARGIN_DBM10 12            // duty threshold = baseline + 1.2 dB: TBD
#define DUTY_THRESHOLD_MAX_DBM10 (-360) // never higher, so a strong signal always counts as "on": TBD

#define QUIET_PERMILLE 50  // the quiet level is the 5th percentile of a window: TBD
#define HIST_SHIFT 2       // 4 ADC counts (about 0.1 dB) per bin
#define HIST_BINS ((ADC_MAX_COUNTS + 1) >> HIST_SHIFT)

#define WOBBLE_LAG_WINDOWS 150      // learn from levels about 15 s old, so a rising drone is not counted: TBD
#define WOBBLE_MEAN_WINDOWS 10      // compare 1 s averages
#define WOBBLE_AVERAGE_WINDOWS 300  // longest averaging length, 30 s: TBD
#define WOBBLE_READY_WINDOWS 100    // values learned before the margin is used: TBD
#define WOBBLE_MULTIPLIER 3         // margin = 3 x the mean deviation: TBD
#define WOBBLE_MIN_MARGIN_DBM10 12  // never below 1.2 dB: TBD
#define WOBBLE_MAX_MARGIN_DBM10 40  // never above 4 dB, so repeated rises cannot hide the next one: TBD
#define WOBBLE_NOW_BELOW_DBM10 6    // the current window may be this far under the threshold: TBD

#define HEALTH_LOW_COUNTS 400    // under about 0.32 V: no signal from the board (idle is 856): TBD
#define HEALTH_RAIL_COUNTS 4000  // stuck against 3.3 V: TBD
#define HEALTH_FLAT_SPREAD 1     // max - min over a window, real noise is larger: TBD
#define HEALTH_FAIL_WINDOWS 5    // 0.5 s of bad windows before the sector is DEGRADED
#define HEALTH_RECOVER_WINDOWS 20 // 2 s of good windows before it is trusted again

#define TIER_FAST_MDB_PER_S 800     // rising this fast or faster is tier 3: TBD
#define TIER_SHORT_WINDOWS 100      // a strong signal that never rose buzzes for 10 s
#define TIER_HELD_WINDOWS 300       // a signal that rose and then holds buzzes for 30 s
#define TIER_RISE_AGAIN_DBM10 30    // then stays silent until it is 3 dB stronger
#define TIER_HOLD_BELOW_DBM10 30    // a risen signal is "still there" within 3 dB of its peak
#define TIER_DOWN_WINDOWS 30        // 3 s before stepping down, to stop chatter

#define IMU_ONE_G_LSB 4096
#define IMU_GYRO_LSB_PER_DPS_X10 328 // 32.8 LSB per deg/s
#define IMU_SAMPLE_MS 10
#define IMU_CAL_SAMPLES 100          // 1 s of stillness
#define IMU_STILL_GYRO_LSB 100       // about 3 deg/s peak to peak: TBD
#define IMU_STILL_ACCEL_LSB 300      // about 0.07 g peak to peak: TBD
#define IMU_STEP_HIGH_LSB 600        // a step rises this far above 1 g (0.15 g): TBD
#define IMU_STEP_LOW_LSB 200         // and must fall back to this before the next
#define IMU_STEP_MIN_MS 250          // two steps are never closer than this
#define IMU_STEP_MAX_MS 1000         // or further apart than this while walking
#define IMU_WALK_STEPS 4             // this many in a row means walking
#define IMU_MOTOR_SETTLE_MS 300      // the motor keeps shaking this long after it stops
#define IMU_TURN_MDEG 45000          // a turn is 45 degrees ...
#define IMU_TURN_SLOTS 20            // ... within 2 s, checked every 100 ms
#define IMU_VIBRATION_PEAKS 3        // this many too-fast peaks in a row is vibration, not walking
#define IMU_GRAVITY_LOW_LSB 2048     // only learn "down" while the total is 0.5 g ...
#define IMU_GRAVITY_HIGH_LSB 6144    // ... to 1.5 g, so falls and impacts are ignored

#define FUSION_TURN_HOLD_WINDOWS 80     // for 8 s after a turn, a new alert may be the turn's doing: TBD
#define FUSION_TURN_MARGIN_DBM10 30     // unless 3 dB stronger than anything before the turn: TBD
#define FUSION_HISTORY_SECONDS 30       // "before" means these 30 s
#define FUSION_WALK_FAST_MDB_PER_S 1000 // while walking, a rise this fast is not your own walking: TBD

#define IMU_FAIL_ERRORS 3          // this many bad reads in a row start a reset
#define IMU_FROZEN_SAMPLES 50      // identical readings for 0.5 s: a live sensor always has noise
#define IMU_GOOD_SAMPLES 20        // good readings in a row before it is trusted again
#define IMU_RESET_EVERY_SAMPLES 50 // try a reset every 0.5 s while it is down
#define IMU_GIVE_UP_SAMPLES 500    // down for 5 s: carry on without it
#define CONFIRM_WINDOWS_NO_IMU (2 * CONFIRM_WINDOWS) // radio only, so ask for more evidence

#define SOAK_STATUS_EVERY_MS 3600000u // one status entry an hour
#define SOAK_ALERT_WINDOWS 100        // keep 10 s of full records when an alert starts
#define SOAK_WATCHDOG_MS 2000         // restart if the main loop stops for this long
#define APP_TEST_TIER_MS 30000u
#define MONITOR_EVERY_WINDOWS 10

#define AD8317_ZERO_DBM_MV 400
#define AD8317_MV_PER_DB 22
#define AD8317_DEAD_MV 200
#define AD8317_STUCK_MV 2500

#endif