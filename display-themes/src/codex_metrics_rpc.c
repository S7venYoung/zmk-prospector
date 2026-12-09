/* SPDX-License-Identifier: MIT */
#include "codex_metrics.h"
#include <pb_decode.h>
#include <pb_encode.h>
#include <zmk/studio/custom.h>
#include <codex_metrics.pb.h>
#include <zephyr/logging/log.h>
LOG_MODULE_REGISTER(prospector_codex_metrics_rpc,CONFIG_ZMK_LOG_LEVEL);
static bool metrics_request(const zmk_custom_CallRequest *request,pb_callback_t *encoded);
static struct zmk_rpc_custom_subsystem_meta metadata={.security=ZMK_STUDIO_RPC_HANDLER_UNSECURED};
ZMK_RPC_CUSTOM_SUBSYSTEM(s7venyoung__codex_metrics,&metadata,metrics_request);
ZMK_RPC_CUSTOM_SUBSYSTEM_RESPONSE_BUFFER(s7venyoung__codex_metrics,s7venyoung_codex_metrics_Response);
static bool metrics_request(const zmk_custom_CallRequest *request,pb_callback_t *encoded) {
    s7venyoung_codex_metrics_Response *response=
        ZMK_RPC_CUSTOM_SUBSYSTEM_RESPONSE_BUFFER_ALLOCATE(s7venyoung__codex_metrics,encoded);
    s7venyoung_codex_metrics_Request incoming=s7venyoung_codex_metrics_Request_init_zero;
    pb_istream_t stream=pb_istream_from_buffer(request->payload.bytes,request->payload.size);
    response->has_status=true;
    bool decoded=pb_decode(&stream,s7venyoung_codex_metrics_Request_fields,&incoming);
    response->status.ok=false;
    if (decoded && incoming.which_request_type==s7venyoung_codex_metrics_Request_set_metrics_tag) {
        s7venyoung_codex_metrics_Metrics *m=&incoming.request_type.set_metrics;
        response->status.ok=zmk_codex_metrics_update(m->five_hour_used_percent,m->week_used_percent,m->reset_in_minutes,m->week_reset_seconds)==0;
    } else if (decoded && incoming.which_request_type==s7venyoung_codex_metrics_Request_set_weather_tag) {
        s7venyoung_codex_metrics_Weather *w=&incoming.request_type.set_weather;
        response->status.ok=prospector_weather_update(w->kind,w->temperature_offset,w->is_day,w->age_seconds)==0;
    }
    if(decoded && incoming.which_request_type==s7venyoung_codex_metrics_Request_set_clock_tag)
        response->status.ok=prospector_clock_update(incoming.request_type.set_clock.local_seconds)==0;
    return true;
}
