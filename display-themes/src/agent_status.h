/* SPDX-License-Identifier: MIT */
#pragma once
#include <stdint.h>
enum kurocat_agent_state {
    KUROCAT_AGENT_IDLE,
    KUROCAT_AGENT_THINKING,
    KUROCAT_AGENT_WORKING,
    KUROCAT_AGENT_WAITING,
    KUROCAT_AGENT_DONE,
    KUROCAT_AGENT_ERROR,
};
int kurocat_agent_status_set(unsigned state, uint32_t ttl_ms);
enum kurocat_agent_state kurocat_agent_status_get(void);
