/* SPDX-License-Identifier: MIT */
#include "agent_status.h"
#include <pb_decode.h>
#include <pb_encode.h>
#include <zmk/studio/custom.h>
#include <prospector_agent.pb.h>
#include <zephyr/logging/log.h>
LOG_MODULE_REGISTER(prospector_agent_status_rpc, CONFIG_ZMK_LOG_LEVEL);
static bool agent_request(const zmk_custom_CallRequest *request, pb_callback_t *encoded);
static struct zmk_rpc_custom_subsystem_meta agent_meta = {
    .security = ZMK_STUDIO_RPC_HANDLER_UNSECURED,
};
ZMK_RPC_CUSTOM_SUBSYSTEM(s7venyoung__agent_status, &agent_meta, agent_request);
ZMK_RPC_CUSTOM_SUBSYSTEM_RESPONSE_BUFFER(s7venyoung__agent_status, s7venyoung_agent_status_Response);
static bool agent_request(const zmk_custom_CallRequest *request, pb_callback_t *encoded) {
    s7venyoung_agent_status_Response *response =
        ZMK_RPC_CUSTOM_SUBSYSTEM_RESPONSE_BUFFER_ALLOCATE(s7venyoung__agent_status, encoded);
    s7venyoung_agent_status_Request incoming = s7venyoung_agent_status_Request_init_zero;
    pb_istream_t stream = pb_istream_from_buffer(request->payload.bytes, request->payload.size);
    response->accepted = pb_decode(&stream, s7venyoung_agent_status_Request_fields, &incoming) &&
                         kurocat_agent_status_set(incoming.state, incoming.ttl_ms) == 0;
    return true;
}
