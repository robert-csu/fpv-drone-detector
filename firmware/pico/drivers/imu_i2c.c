#include "imu_i2c.h"

#include "hardware/i2c.h"
#include "pico/stdlib.h"

#define ADDRESS 0x68
#define SDA_PIN 4
#define SCL_PIN 5
#define BAUD 100000u
#define TIMEOUT_US 3000u

#define REG_CONFIG 0x1A
#define REG_GYRO_CONFIG 0x1B
#define REG_ACCEL_CONFIG 0x1C
#define REG_ACCEL_XOUT_H 0x3B
#define REG_PWR_MGMT_1 0x6B

static int write_register(uint8_t reg, uint8_t value){
    const uint8_t data[2] = { reg, value };
    return i2c_write_timeout_us(i2c0, ADDRESS, data, 2, false, TIMEOUT_US) == 2;
}

int imu_i2c_init(void){
    i2c_init(i2c0, BAUD);
    gpio_set_function(SDA_PIN, GPIO_FUNC_I2C);
    gpio_set_function(SCL_PIN, GPIO_FUNC_I2C);
    gpio_pull_up(SDA_PIN);
    gpio_pull_up(SCL_PIN);

    return write_register(REG_PWR_MGMT_1, 0x00)      // wake up
        && write_register(REG_CONFIG, 0x03)          // 44 Hz low-pass, less motor noise
        && write_register(REG_GYRO_CONFIG, 0x10)     // +-1000 deg/s
        && write_register(REG_ACCEL_CONFIG, 0x10);   // +-8 g
}

static int16_t big_endian(const uint8_t *bytes){
    return (int16_t)(uint16_t)((bytes[0] << 8) | bytes[1]);
}

int imu_i2c_read(imu_sample_t *sample){
    const uint8_t reg = REG_ACCEL_XOUT_H;
    uint8_t raw[14];
    if(i2c_write_timeout_us(i2c0, ADDRESS, &reg, 1, true, TIMEOUT_US) != 1){
        return 0;
    }
    if(i2c_read_timeout_us(i2c0, ADDRESS, raw, sizeof(raw), false, TIMEOUT_US) != (int)sizeof(raw)){
        return 0;
    }
    sample->ax = big_endian(raw);
    sample->ay = big_endian(raw + 2);
    sample->az = big_endian(raw + 4);
    sample->gx = big_endian(raw + 8);
    sample->gy = big_endian(raw + 10);
    sample->gz = big_endian(raw + 12);
    return 1;
}
