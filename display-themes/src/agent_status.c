/* SPDX-License-Identifier: MIT */
#include "agent_status.h"
#include <errno.h>
#include <zephyr/kernel.h>
K_MUTEX_DEFINE(agent_status_mutex);
static enum kurocat_agent_state current_state;
static uint32_t received_at, lifetime;
int kurocat_agent_status_set(unsigned state, uint32_t ttl_ms) {
    if (state > KUROCAT_AGENT_ERROR || (state && (ttl_ms < 1000 || ttl_ms > 30000)))
        return -EINVAL;
    k_mutex_lock(&agent_status_mutex, K_FOREVER);
    current_state = state;
    received_at = k_uptime_get_32();
    lifetime = ttl_ms;
    k_mutex_unlock(&agent_status_mutex);
    return 0;
}
enum kurocat_agent_state kurocat_agent_status_get(void) {
    k_mutex_lock(&agent_status_mutex, K_FOREVER);
    if (current_state && (uint32_t)(k_uptime_get_32() - received_at) >= lifetime)
        current_state = KUROCAT_AGENT_IDLE;
    enum kurocat_agent_state result = current_state;
    k_mutex_unlock(&agent_status_mutex);
    return result;
}
