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

static struct prospector_weather weather;
static uint32_t weather_received_at, weather_age;
int prospector_weather_update(uint32_t kind, uint32_t temperature_offset, bool is_day, uint32_t age_seconds) {
    if (kind > 6 || temperature_offset < 200 || temperature_offset > 1600 || age_seconds > 604800) return -EINVAL;
    k_mutex_lock(&codex_metrics_mutex, K_FOREVER);
    weather=(struct prospector_weather){.present=kind!=0,.kind=kind,.is_day=is_day,
        .temperature_deci_c=(int16_t)((int)temperature_offset-1000)};
    weather_received_at=k_uptime_get_32();weather_age=age_seconds;
    k_mutex_unlock(&codex_metrics_mutex);return 0;
}
struct prospector_weather prospector_weather_get(void) {
    k_mutex_lock(&codex_metrics_mutex,K_FOREVER);
    struct prospector_weather result=weather;
    result.stale=weather_age+(uint32_t)(k_uptime_get_32()-weather_received_at)/1000>=3600;
    k_mutex_unlock(&codex_metrics_mutex);return result;
}

static bool clock_present;
static uint32_t clock_seconds, clock_received;
int prospector_clock_update(uint32_t seconds) {
    if(seconds>=86400)return -EINVAL;
    k_mutex_lock(&codex_metrics_mutex,K_FOREVER);
    clock_present=true;clock_seconds=seconds;clock_received=k_uptime_get_32();
    k_mutex_unlock(&codex_metrics_mutex);return 0;
}
static void format_clock(uint32_t seconds, char text[6]) {
    seconds%=86400;
    text[0]='0'+seconds/36000;text[1]='0'+seconds/3600%10;text[2]=':';
    text[3]='0'+seconds%3600/600;text[4]='0'+seconds/60%10;text[5]=0;
}
void prospector_reset_clock_get(int32_t remaining_seconds, char text[6]) {
    k_mutex_lock(&codex_metrics_mutex,K_FOREVER);
    if(clock_present && remaining_seconds>=0) {
        uint32_t seconds=clock_seconds+(uint32_t)(k_uptime_get_32()-clock_received)/1000;
        format_clock(seconds+(uint32_t)remaining_seconds,text);
    } else {text[0]=text[1]=text[3]=text[4]='-';text[2]=':';text[5]=0;}
    k_mutex_unlock(&codex_metrics_mutex);
}
void prospector_clock_get(char text[6]) { prospector_reset_clock_get(0,text); }
