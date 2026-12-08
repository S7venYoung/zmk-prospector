/* SPDX-License-Identifier: MIT */
#include "codex_metrics.h"
#include <zephyr/kernel.h>
#include <errno.h>
K_MUTEX_DEFINE(codex_metrics_mutex);
static struct zmk_codex_metrics data;
static uint32_t received_at;
int zmk_codex_metrics_update(uint32_t five_hour_used, uint32_t week_used,
                             uint32_t reset_minutes, uint32_t week_reset_seconds) {
    if ((five_hour_used>100&&five_hour_used!=255)||(week_used>100&&week_used!=255)||
        reset_minutes>32u*24u*60u||week_reset_seconds>32u*86400u) return -EINVAL;
    k_mutex_lock(&codex_metrics_mutex,K_FOREVER);
    data=(struct zmk_codex_metrics){.valid=true,
        .five_hour_used_percent=five_hour_used==255?-1:(int)five_hour_used,
        .week_used_percent=week_used==255?-1:(int)week_used,
        .reset_seconds=reset_minutes?(int32_t)(reset_minutes*60u):-1,
        .week_reset_seconds=week_reset_seconds?(int32_t)week_reset_seconds:-1};
    received_at=k_uptime_get_32();k_mutex_unlock(&codex_metrics_mutex);return 0;
}
struct zmk_codex_metrics zmk_codex_metrics_get(void) {
    k_mutex_lock(&codex_metrics_mutex,K_FOREVER);
    struct zmk_codex_metrics result=data;
    uint32_t age=(uint32_t)(k_uptime_get_32()-received_at);
    if(age>=90000)result.valid=false;
    if(result.valid) {
        int32_t seconds=(int32_t)(age/1000);
        if(result.reset_seconds>=0) {
            result.reset_seconds-=seconds;
            if(result.reset_seconds<=0){result.reset_seconds=-1;result.five_hour_used_percent=-1;}
        }
        if(result.week_reset_seconds>=0) {
            result.week_reset_seconds-=seconds;
            if(result.week_reset_seconds<=0){result.week_reset_seconds=-1;result.week_used_percent=-1;}
        }
    }
    k_mutex_unlock(&codex_metrics_mutex);return result;
}
