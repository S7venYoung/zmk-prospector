/* Host codec check for the existing native companion channel. */
#include <assert.h>
#include <string.h>
#include <pb_encode.h>
#include "codex_metrics_rpc.c"
uint32_t host_ticks;
int main(void) {
    pb_callback_t response={0};
    /* Native Request.set_metrics: used5h=28, reset=138 minutes, used7d=59. */
    zmk_custom_CallRequest packet={.payload={.size=9,.bytes={10,7,8,28,32,138,1,40,59}}};
    assert(metrics_request(&packet,&response)&&test_response.status.ok);
    struct zmk_codex_metrics current=zmk_codex_metrics_get();
    assert(current.valid&&current.five_hour_used_percent==28&&current.week_used_percent==59);
    assert(current.reset_seconds==8280&&current.week_reset_seconds==-1);
    uint8_t ack[4];pb_ostream_t out=pb_ostream_from_buffer(ack,4);
    assert(pb_encode(&out,s7venyoung_codex_metrics_Response_fields,&test_response));
    assert(out.bytes_written==4&&ack[0]==10&&ack[1]==2&&ack[2]==8&&ack[3]==1);
    /* An older three-field sender leaves weekly and reset data unknown. */
    packet.payload.size=4;packet.payload.bytes[0]=10;packet.payload.bytes[1]=2;
    packet.payload.bytes[2]=8;packet.payload.bytes[3]=28;
    assert(metrics_request(&packet,&response)&&test_response.status.ok);
    current=zmk_codex_metrics_get();assert(current.week_used_percent==-1&&current.reset_seconds==-1);
    packet.payload.bytes[3]=101;
    assert(metrics_request(&packet,&response)&&!test_response.status.ok);
    assert(zmk_codex_metrics_get().five_hour_used_percent==28);
    packet.payload.size=2;packet.payload.bytes[1]=255;
    assert(metrics_request(&packet,&response)&&!test_response.status.ok);
    host_ticks=0xfffffff0;assert(zmk_codex_metrics_update(28,59,138,280800)==0);
    host_ticks=2000;current=zmk_codex_metrics_get();assert(current.reset_seconds==8278&&current.week_reset_seconds==280798);
    host_ticks=90000;assert(!zmk_codex_metrics_get().valid);
    uint8_t weather_packet[]={18,9,8,4,16,162,7,24,0,32,0};
    packet.payload.size=sizeof(weather_packet);memcpy(packet.payload.bytes,weather_packet,sizeof(weather_packet));
    assert(metrics_request(&packet,&response)&&test_response.status.ok);
    assert(prospector_weather_get().kind==4&&prospector_weather_get().temperature_deci_c==-70);
    host_ticks+=3600000;assert(prospector_weather_get().stale);
    weather_packet[3]=9;memcpy(packet.payload.bytes,weather_packet,sizeof(weather_packet));
    assert(metrics_request(&packet,&response)&&!test_response.status.ok);
    assert(prospector_weather_get().kind==4);
    char time[6];prospector_clock_get(time);assert(!strcmp(time,"--:--"));
    assert(prospector_clock_update(86400)<0);
    uint8_t clock_packet[]={26,4,8,254,162,5};
    packet.payload.size=sizeof(clock_packet);memcpy(packet.payload.bytes,clock_packet,sizeof(clock_packet));
    assert(metrics_request(&packet,&response)&&test_response.status.ok);
    prospector_clock_get(time);assert(!strcmp(time,"23:59"));
    host_ticks+=2000;prospector_clock_get(time);assert(!strcmp(time,"00:00"));
    assert(prospector_clock_update(23*3600+50*60)==0);
    prospector_reset_clock_get(20*60,time);assert(!strcmp(time,"00:10"));
    prospector_reset_clock_get(3*86400+20*60,time);assert(!strcmp(time,"00:10"));
    prospector_reset_clock_get(-1,time);assert(!strcmp(time,"--:--"));
    assert(zmk_codex_metrics_update(28,59,138,280800)==0);
    struct zmk_codex_metrics before=zmk_codex_metrics_get();
    char reset_before[6];prospector_reset_clock_get(before.reset_seconds,reset_before);
    host_ticks+=61000;before=zmk_codex_metrics_get();
    prospector_reset_clock_get(before.reset_seconds,time);assert(!strcmp(time,reset_before));
    return 0;
}
