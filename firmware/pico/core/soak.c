#include "soak.h"

#include <string.h>

void soak_init(soak_t *soak){
    memset(soak, 0, sizeof(*soak));
}

int soak_keep_window(soak_t *soak, int tier, int walking){
    int alerting = tier >= 2;
    if(alerting && !soak->was_alerting){
        soak->alert_left = SOAK_ALERT_WINDOWS;
    }
    soak->was_alerting = alerting;

    if(soak->alert_left > 0){
        soak->alert_left--;
        return 1;
    }
    return walking;
}

int soak_status_due(soak_t *soak, uint32_t t_ms){
    if((int32_t)(t_ms - soak->status_at_ms) < 0){
        return 0;
    }
    soak->status_at_ms = t_ms + SOAK_STATUS_EVERY_MS;
    return 1;
}

command_t soak_command(soak_t *soak, int c){
    static const char word[] = "ERASE";

    if(c == word[soak->typed]){
        if(++soak->typed == sizeof(word) - 1){
            soak->typed = 0;
            return COMMAND_ERASE;
        }
        return COMMAND_NONE;
    }
    soak->typed = c == word[0] ? 1 : 0;
    switch(c){
        case 'd':
            return COMMAND_DUMP;
        case 'm':
            return COMMAND_MONITOR;
        case 't':
            return COMMAND_TEST;
        default:
            return COMMAND_NONE;
    }
}