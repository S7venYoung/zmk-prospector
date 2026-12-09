/* SPDX-License-Identifier: MIT */
#pragma once
#include <stdbool.h>
#include <stdint.h>
/* Read-only display view of the existing s7venyoung__codex_metrics channel. */
struct zmk_codex_metrics {
    bool valid;
    int five_hour_used_percent;
    int week_used_percent;
    int32_t reset_seconds;
    int32_t week_reset_seconds;
};
struct zmk_codex_metrics zmk_codex_metrics_get(void);
int zmk_codex_metrics_update(uint32_t five_hour_used, uint32_t week_used,
                             uint32_t reset_minutes, uint32_t week_reset_seconds);

struct prospector_weather { bool present, stale, is_day; uint8_t kind; int16_t temperature_deci_c; };
int prospector_weather_update(uint32_t kind, uint32_t temperature_offset, bool is_day, uint32_t age_seconds);
struct prospector_weather prospector_weather_get(void);

int prospector_clock_update(uint32_t local_seconds);
void prospector_clock_get(char text[6]);

void prospector_reset_clock_get(int32_t remaining_seconds, char text[6]);
