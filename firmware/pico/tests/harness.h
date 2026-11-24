#ifndef HARNESS_H
#define HARNESS_H

#include <stdio.h>

static int g_checks_run = 0;
static int g_checks_failed = 0;

#define CHECK(condition) do { \
    g_checks_run++; \
    if (!(condition)) { \
        g_checks_failed++; \
        fprintf(stderr, "%s:%d: CHECK failed: %s\n", __FILE__, __LINE__, #condition); \
    } \
} while(0)

#define CHECK_EQ_INT(a, b) do { \
    g_checks_run++; \
    long long a_ = (long long)(a); \
    long long b_ = (long long)(b); \
    if (a_ != b_) { \
        g_checks_failed++; \
        fprintf(stderr, "Check failed at %s:%d: expected %lld, got %lld\n", __FILE__, __LINE__, b_, a_); \
    } \
} while(0)

#define CHECK_NEAR(actual, expected, tolerance) do { \
    g_checks_run++; \
    long long actual_ = (long long)(actual); \
    long long expected_ = (long long)(expected); \
    long long tolerance_ = (long long)(tolerance); \
    if (actual_ < expected_ - tolerance_ || actual_ > expected_ + tolerance_) { \
        g_checks_failed++; \
        fprintf(stderr, "%s:%d: CHECK_NEAR failed: %s = %lld, expected %lld +/- %lld\n",  __FILE__, __LINE__, #actual, actual_, expected_, tolerance_);\
    } \
} while(0)

static inline int harness_exit(void){
    if(g_checks_run == 0){
        fprintf(stderr, "harness: test ran zero checks\n");
        return 1;
    }
    if(g_checks_failed > 0){
        return 1;
    }
    return 0;
}

#endif // HARNESS_H