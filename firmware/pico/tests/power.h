#ifndef POWER_H
#define POWER_H

#include <math.h>
#include <stdint.h>

static inline double add_dbm(double a_dbm, double b_dbm){
    double a_mw = pow(10.0, a_dbm / 10.0);
    double b_mw = pow(10.0, b_dbm / 10.0);
    return 10.0 * log10(a_mw + b_mw);
}

static inline uint16_t add_counts(uint16_t a, uint16_t b){
    if(a == 0){
        return b;
    }
    if(b == 0){
        return a;
    }
    double a_dbm = ((double)a * 0.26079 - 747.0) / 10.0;
    double b_dbm = ((double)b * 0.26079 - 747.0) / 10.0;
    long counts = lround((add_dbm(a_dbm, b_dbm) * 10.0 + 747.0) / 0.26079);
    return (uint16_t)(counts > 4095 ? 4095 : counts);
}

#endif