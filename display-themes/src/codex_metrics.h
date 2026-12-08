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
