/* SPDX-License-Identifier: MIT
 * Native LVGL adaptation of qianyiai/KuroCat's black 2D skin.
 * Palette and character cues: KuroCat Contributors, MIT, see artwork/KuroCat-LICENSE.
 * WPM drives a typing animation, not a per-key event reconstruction.
 */
#include "kurocat_layout.h"
#include "agent_status.h"
#include "codex_metrics.h"
#include "kurocat_frames.h"
#include <draw/lv_image_decoder_private.h>
#include <stdio.h>
#include <string.h>
LV_FONT_DECLARE(kurocat_text_9);
LV_FONT_DECLARE(kurocat_text_12);
LV_FONT_DECLARE(kurocat_digits_20);
static lv_obj_t *root, *scene, *monitor_surface, *agent_label;
static lv_obj_t *values[2], *resets[2], *percents[2], *bars[2];
static lv_timer_t *motion_timer;
static lv_obj_t *weather_label;
static struct prospector_weather window_weather;
static unsigned weather_phase;
static char clock_text[6]="--:--";
static enum kurocat_agent_state agent_state;
static uint8_t wpm, phase;
static bool live, light;
static uint32_t elapsed, quota_checked_at;

/* The source engine renders offline at 2x; firmware decodes only one indexed frame.
 * This preserves the original curves, keyboard legends and antialiasing without a JS runtime. */
static uint8_t frame_data[1024 + KUROCAT_FRAME_WIDTH * KUROCAT_FRAME_HEIGHT];
static lv_image_dsc_t frame_image = {
    .header = {.magic = LV_IMAGE_HEADER_MAGIC, .cf = LV_COLOR_FORMAT_I8,
               .w = KUROCAT_FRAME_WIDTH, .h = KUROCAT_FRAME_HEIGHT,
               .stride = KUROCAT_FRAME_WIDTH},
    .data_size = sizeof(frame_data), .data = frame_data,
};
/* Stream one RGBA scanline to LVGL, avoiding a full 140 KB I8-to-RGBA allocation
 * on the receiver's 48 KB LVGL heap. The indexed playback buffer stays bounded. */
static lv_image_decoder_t *frame_decoder;
static LV_ATTRIBUTE_MEM_ALIGN uint8_t scanline[KUROCAT_FRAME_WIDTH * 4];
static lv_draw_buf_t scanline_buffer;
static lv_result_t frame_info(lv_image_decoder_t *decoder, lv_image_decoder_dsc_t *dsc,
                              lv_image_header_t *header) {
    (void)decoder;
    if (dsc->src != &frame_image) return LV_RESULT_INVALID;
    *header = frame_image.header;
    header->cf = LV_COLOR_FORMAT_ARGB8888;
    header->stride = KUROCAT_FRAME_WIDTH * 4;
    return LV_RESULT_OK;
}
static lv_result_t frame_open(lv_image_decoder_t *decoder, lv_image_decoder_dsc_t *dsc) {
    (void)decoder;
    if (dsc->src != &frame_image) return LV_RESULT_INVALID;
    dsc->args.no_cache = true;
    dsc->decoded = NULL;
    return LV_RESULT_OK;
}
static lv_result_t frame_area(lv_image_decoder_t *decoder, lv_image_decoder_dsc_t *dsc,
                              const lv_area_t *full, lv_area_t *area) {
    (void)decoder;
    if (area->y1 == LV_COORD_MIN) { *area = *full; area->y2 = area->y1; }
    else { area->y1++; area->y2++; }
    if (area->y1 > full->y2) return LV_RESULT_INVALID;
    int width = lv_area_get_width(area);
    if (area->x1 < 0 || area->y1 < 0 || area->x2 >= KUROCAT_FRAME_WIDTH ||
        area->y2 >= KUROCAT_FRAME_HEIGHT) return LV_RESULT_INVALID;
    for (int x = 0; x < width; x++) {
        unsigned index = frame_data[1024 + area->y1 * KUROCAT_FRAME_WIDTH + area->x1 + x];
        memcpy(scanline + x * 4, kurocat_palette + index * 4, 4);
    }
    if (lv_draw_buf_init(&scanline_buffer, width, 1, LV_COLOR_FORMAT_ARGB8888,
                         width * 4, scanline, sizeof(scanline)) != LV_RESULT_OK)
        return LV_RESULT_INVALID;
    dsc->decoded = &scanline_buffer;
    return LV_RESULT_OK;
}
static unsigned displayed_frame = KUROCAT_FRAME_COUNT;
static void show_frame(unsigned index) {
    if (index >= KUROCAT_FRAME_COUNT || index == displayed_frame) return;
    const struct kurocat_frame *frame = &kurocat_frames[index];
    const uint8_t *source = frame->runs, *end = source + frame->size;
    size_t out = 0;
    const size_t total = KUROCAT_FRAME_WIDTH * KUROCAT_FRAME_HEIGHT;
    uint8_t *pixels = frame_data + 1024;
    memcpy(frame_data, kurocat_palette, 1024);
    while (source < end && out < total) {
        unsigned flags = *source++;
        for (unsigned bit = 0; bit < 8 && out < total; bit++) {
            if (flags & (1u << bit)) {
                if (end - source < 2) return;
                unsigned code = source[0] | ((unsigned)source[1] << 8);
                source += 2;
                unsigned distance = (code >> 4) + 1, count = (code & 15) + 3;
                if ((code & 15) == 15) {
                    if (source == end) return;
                    count = 18 + *source++;
                }
                if (distance > out || count > total - out) return;
                while (count--) { pixels[out] = pixels[out - distance] ^ kurocat_base[out - distance] ^ kurocat_base[out]; out++; }
            } else {
                if (source == end) return;
                pixels[out] = *source++ ^ kurocat_base[out];
                out++;
            }
        }
    }
    if (out != total) return;
    lv_image_cache_drop(&frame_image);
    displayed_frame = index;
    lv_image_set_src(scene, &frame_image);
    lv_obj_invalidate(scene);
}
static unsigned pose_frame(void) {
    if (agent_state == KUROCAT_AGENT_THINKING || agent_state == KUROCAT_AGENT_WAITING)
        return 4 + phase % 8;
    if (agent_state == KUROCAT_AGENT_WORKING || (agent_state == KUROCAT_AGENT_IDLE && live && wpm))
        return 12 + phase % 12;
    if (agent_state == KUROCAT_AGENT_DONE) return 24 + (phase < 8 ? phase : 7);
    if (agent_state == KUROCAT_AGENT_ERROR) return 32 + phase % 6;
    return 0;
}
/* Native room backdrop, shared between the two reference palettes. */
static void block(lv_layer_t *layer, int x, int y, int w, int h, uint32_t color, int radius) {
    lv_draw_rect_dsc_t d; lv_draw_rect_dsc_init(&d);
    d.bg_color = lv_color_hex(color); d.bg_opa = LV_OPA_COVER; d.radius = radius;
    lv_area_t a = {x,y,x+w-1,y+h-1}; lv_draw_rect(layer,&d,&a);
}
static void line(lv_layer_t *layer, int x, int y, int xx, int yy, uint32_t color, int width) {
    lv_draw_line_dsc_t d; lv_draw_line_dsc_init(&d);
    d.p1=(lv_point_precise_t){x,y};d.p2=(lv_point_precise_t){xx,yy};
    d.color=lv_color_hex(color);d.width=width;d.opa=LV_OPA_COVER;
    d.round_start=d.round_end=true;lv_draw_line(layer,&d);
}
static uint32_t foreground(void) { return light ? 0x394638 : 0xE1E7E9; }
static uint32_t accent(void) { return light ? 0x789952 : 0xD4F044; }
static uint32_t status_color(void) {
    if (agent_state == KUROCAT_AGENT_ERROR) return light ? 0xCA6558 : 0xF18C8C;
    if (agent_state == KUROCAT_AGENT_THINKING) return light ? 0x5285A0 : 0x9FC6EE;
    if (agent_state == KUROCAT_AGENT_WAITING) return light ? 0xA58045 : 0xEFC16D;
    return accent();
}
static const char *status_text(void) {
    const char *names[] = {"• 空闲", "• 思考中", "• 工作中", "• 等待确认", "• 任务完成", "• 出现错误"};
    return names[agent_state];
}
static void draw_clock(lv_layer_t* layer) {
    static const unsigned masks[10] = {0x3F, 0x06, 0x5B, 0x4F, 0x66, 0x6D, 0x7D, 0x07, 0x7F, 0x6F};
    /* A B C D E F G: top, upper-right, lower-right, bottom, lower-left,
     * upper-left, middle. Dim segments keep the electronic-clock character. */
    static const int segments[7][4] = {{2, 0, 6, 2}, {8, 2, 2, 5}, {8, 9, 2, 5}, {2, 14, 6, 2},
                                       {0, 9, 2, 5}, {0, 2, 2, 5}, {2, 7, 6, 2}};
    const int positions[5] = {205, 217, 229, 237, 249};
    const uint32_t on = 0x17191A;
    const uint32_t off = 0xD2D5D3;
    for (int i = 0; i < 5; i++) {
        if (i == 2) {
            block(layer, positions[i] + 2, 19, 2, 2, on, 0);
            block(layer, positions[i] + 2, 25, 2, 2, on, 0);
            continue;
        }
        const char digit = clock_text[i];
        unsigned mask = digit >= '0' && digit <= '9' ? masks[digit - '0'] : 0x40;
        for (int j = 0; j < 7; j++)
            block(layer, positions[i] + segments[j][0], 15 + segments[j][1], segments[j][2],
                  segments[j][3], mask & (1u << j) ? on : off, 0);
    }
}
static void draw_room(lv_event_t *e) {
    lv_layer_t* layer = lv_event_get_layer(e);
    /* Wall-mounted instruments align with the window and computer below. */
    uint32_t rim = light ? 0xC6AD86 : 0x53606A;
    uint32_t face = light ? 0xFFFDF6 : 0x172731;
    line(layer, 49, 4, 49, 8, rim, 1);
    block(layer, 19, 8, 65, 29, rim, 4);
    block(layer, 21, 10, 61, 25, face, 3);
    block(layer, 28, 14, 5, 14, light ? 0xD8D7C7 : 0x6A7B86, 2);
    block(layer, 29, 19, 3, 11, 0xDC7965, 1);
    block(layer, 26, 26, 9, 7, 0xDC7965, 4);
    line(layer, 233, 4, 233, 8, rim, 1);
    block(layer, 200, 8, 66, 29, rim, 4);
    block(layer, 202, 10, 62, 25, 0xE4E6E3, 3);
    draw_clock(layer);
    bool day=window_weather.present?window_weather.is_day:light;
    unsigned kind=window_weather.present?window_weather.kind:1;
    uint32_t frame=light?0xCBA56F:0x46535C;
    uint32_t sky=day?(kind==1?0xBFE2EC:0x9BB8C4):(kind==1?0x182833:0x273A4B);
    /* Cream room uses a bright daytime window, including overcast weather.
     * Keep actual night blue and moonlit; never replace the host day/night flag. */
    if(light)sky=day?(kind==1?0x42ACF2:(kind==2?0x79C5F2:(kind==4?0xA8D7F2:0x91BDD9))):(kind==1?0x25456B:0x354E69);
    block(layer,22,43,57,65,frame,5); block(layer,26,47,49,57,sky,2);
    if(day) {
        block(layer,34,53,12,12,0xEEC75C,6);
        block(layer,55,57,12,6,0xFAFCF6,3);block(layer,59,54,8,9,0xFAFCF6,4);
        block(layer,29,80,10,5,0xFAFCF6,3);block(layer,32,78,6,7,0xFAFCF6,3);
    } else {
        block(layer,34,53,12,12,0xE8DFA4,6);block(layer,38,50,11,12,sky,6);
        block(layer,59,53,2,2,0x9AA9B2,1);block(layer,67,67,2,2,0x9AA9B2,1);
        block(layer,32,81,2,2,0x9AA9B2,1);
    }
    if(kind!=1) {
        block(layer,26,47,49,40,sky,0);
        block(layer,30,56,25,8,day?(light?0xFFFFFF:0xE4EFED):(light?0xA1B9CD:0x708390),4);
        block(layer,37,52,12,12,day?(light?0xFFFFFF:0xE4EFED):(light?0xA1B9CD:0x708390),6);
        block(layer,52,65,21,7,day?(light?0xEAF6FF:0xD4E1DF):(light?0x839EB8:0x586E80),4);
    }
    const int bx[]={28,40,52,64},bh[]={12,17,10,14};
    for(int i=0;i<4;i++) {
        block(layer,bx[i],104-bh[i],9,bh[i],light?(day?(i%2?0xA6CBAE:0x8EB9AB):0x526C73):0x314652,0);
        block(layer,bx[i]+3,107-bh[i],2,2,light?(day?0xEAF8FF:0xF4DB92):0xB3AF78,0);
    }
    if(!window_weather.stale && (kind==3||kind==4||kind==6)) {
        for(int i=0;i<9;i++) {
            int x=29+(i*13)%42,y=49+(i*11+weather_phase*(kind==4?1:3))%49;
            if(kind==4)block(layer,x,y,2,2,0xF4F7EE,1);
            else line(layer,x,y,x-2,y+4,day?0xD6EDF4:0xA6C2D3,1);
        }
    }
    if(kind==5)for(int i=0;i<3;i++)block(layer,29,81+i*6,43,1,day?0xD5E2DE:0x7A8D99,0);
    if(kind==6){line(layer,63,58,59,65,0xE6C866,2);line(layer,59,65,64,65,0xE6C866,2);line(layer,64,65,60,72,0xE6C866,2);}
    block(layer,49,47,2,57,frame,0);block(layer,26,74,49,2,frame,0);
    block(layer,20,108,61,3,light?0xC6AD86:0x53606A,2);
    /* Shelf, books and plant below the status monitor. */
    block(layer,202,106,62,2,light?0xCCAB7F:0x4D5962,1);
    block(layer,208,101,11,5,light?0xD1B27E:0x63737A,1);
    block(layer,222,102,15,4,light?0x9FB29A:0x697B70,1);
    block(layer,247,99,9,7,light?0xCEAD82:0x617F6A,2);
    line(layer,251,100,247,93,light?0x759B65:0x719779,2);
    line(layer,251,100,255,91,light?0x759B65:0x719779,2);
    /* Cup and a quiet wisp of steam. */
    block(layer,248,143,8,11,light?0xEAE6D8:0xAFB4A7,2);
    block(layer,255,145,5,7,light?0xC4C7B9:0xAFB4A7,3);
    block(layer,256,147,2,3,light?0xF8F4E8:0x20252D,1);
    line(layer,251,138,253,134,light?0xC4C4B6:0x626E76,1);
    line(layer,253,134,251,130,light?0xC4C4B6:0x626E76,1);
    uint32_t wood=light?0xE1BC8C:0x554C58;
    block(layer,18,157,244,8,wood,3);
    block(layer,23,165,6,6,light?0xC3A075:0x413D48,1);
    block(layer,252,165,6,6,light?0xC3A075:0x413D48,1);
    for(int i=0;i<2;i++) {
        int x=20+i*124;
        block(layer,x,173,115,51,light?0xD8D7C7:0x39424D,9);
        block(layer,x+1,174,113,49,light?0xFFFDF6:0x272E36,8);
        block(layer,x+8,201,97,3,light?0xE1E2D5:0x47515B,2);
    }
}
static void draw_monitor(lv_event_t *e) {
    lv_layer_t *layer=lv_event_get_layer(e);
    uint32_t frame=light?0xD0D3C5:0x48555E,screen=light?0xEDF3E7:0x172731;
    block(layer,205,48,57,40,frame,5);block(layer,210,53,47,30,screen,2);
    block(layer,230,88,5,9,frame,0);block(layer,219,97,27,3,frame,1);
    if(agent_state==KUROCAT_AGENT_ERROR) {
        block(layer,229,57,2,11,0xD87D78,1);block(layer,229,71,2,2,0xD87D78,1);
        block(layer,221,77,20,1,0xD87D78,0);
    } else if(agent_state==KUROCAT_AGENT_THINKING||agent_state==KUROCAT_AGENT_WAITING) {
        for(int i=0;i<3;i++)block(layer,222+i*8,66,3,3,(phase%3==i)?status_color():(light?0x91B0BA:0x648497),2);
    } else if(agent_state==KUROCAT_AGENT_DONE) {
        line(layer,223,67,229,73,accent(),2);line(layer,229,73,241,60,accent(),2);
    } else {
        const int x[]={214,230,220,214,230},y[]={58,58,64,70,75},w[]={12,19,20,10,20};
        for(int i=0;i<5;i++)block(layer,x[i],y[i],w[i],1,(i%2)?(light?0x7CA6B0:0x789FAF):(light?0x83A267:0xB2BD82),0);
    }
}

static lv_obj_t *text(int x, int y, int width, const lv_font_t *font,
                      uint32_t color, const char *value) {
    lv_obj_t *label = lv_label_create(root);
    lv_obj_remove_style_all(label);
    lv_obj_set_pos(label, x, y);
    lv_obj_set_size(label, width, font->line_height);
    lv_obj_set_style_text_font(label, font, 0);
    lv_obj_set_style_text_color(label, lv_color_hex(color), 0);
    lv_label_set_long_mode(label, LV_LABEL_LONG_DOT);
    lv_label_set_text(label, value);
    return label;
}
static void update_text(lv_obj_t *label, const char *value) {
    if (strcmp(lv_label_get_text(label),value)) lv_label_set_text(label,value);
}
static void refresh_quota(void) {
    struct zmk_codex_metrics m=zmk_codex_metrics_get();
    int used[]={m.five_hour_used_percent,m.week_used_percent};
    int seconds[]={m.reset_seconds,m.week_reset_seconds};
    for(int i=0;i<2;i++) {
        bool known=m.valid && used[i]>=0 && used[i]<=100;
        char value[32];
        if(known)snprintf(value,sizeof(value),"%u",100-used[i]);else snprintf(value,sizeof(value),"--");
        update_text(values[i],value);update_text(percents[i],known?"%":"");
        unsigned width=known?(97*(100-used[i])+50)/100:0;
        if(width){lv_obj_remove_flag(bars[i],LV_OBJ_FLAG_HIDDEN);lv_obj_set_width(bars[i],width);}
        else lv_obj_add_flag(bars[i],LV_OBJ_FLAG_HIDDEN);
        if(!m.valid||seconds[i]<0)snprintf(value,sizeof(value),"重置 --");
        else if(seconds[i]>=86400)snprintf(value,sizeof(value),"重置 %u天%u时",((seconds[i]+3599)/3600)/24,((seconds[i]+3599)/3600)%24);
        else snprintf(value,sizeof(value),"重置 %02u:%02u",((seconds[i]+59)/60)/60,((seconds[i]+59)/60)%60);
        update_text(resets[i],value);
    }
}
static void refresh_weather(void) {
    struct prospector_weather next=prospector_weather_get();
    bool changed=next.present!=window_weather.present||next.stale!=window_weather.stale||next.kind!=window_weather.kind||next.is_day!=window_weather.is_day||next.temperature_deci_c!=window_weather.temperature_deci_c;
    window_weather=next;
    char value[40]="--°";
    if(next.present) {
        if(!next.stale){int t=next.temperature_deci_c;int rounded=((t<0?-t:t)+5)/10;snprintf(value,sizeof(value),"%s%d°",t<0&&rounded?"-":"",rounded);}
    }
    update_text(weather_label,value);
    if(changed)lv_obj_invalidate(root);
}
static void animate(lv_timer_t *timer) {
    (void)timer;
    if(lv_tick_elaps(quota_checked_at)>=1000){quota_checked_at=lv_tick_get();refresh_quota();refresh_weather();char clock[6];prospector_clock_get(clock);if(strcmp(clock,clock_text)){memcpy(clock_text,clock,6);lv_area_t area={202,10,264,35};lv_obj_invalidate_area(root,&area);}}
    if(window_weather.present&&!window_weather.stale&&(window_weather.kind==3||window_weather.kind==4||window_weather.kind==6)) {
        weather_phase=(weather_phase+1)%980;
        lv_area_t area={26,47,74,103};lv_obj_invalidate_area(root,&area);
    }
    enum kurocat_agent_state next=kurocat_agent_status_get();
    if(next!=agent_state) {
        agent_state=next;elapsed=0;phase=0;
        lv_label_set_text(agent_label,status_text());
        lv_obj_set_style_text_color(agent_label,lv_color_hex(status_color()),0);
        show_frame(pose_frame());lv_obj_invalidate(monitor_surface);
    }
    bool typing=agent_state==KUROCAT_AGENT_WORKING||(agent_state==KUROCAT_AGENT_IDLE&&live&&wpm);
    bool celebration=agent_state==KUROCAT_AGENT_DONE&&phase<7;
    if(!typing&&!celebration&&agent_state!=KUROCAT_AGENT_THINKING&&agent_state!=KUROCAT_AGENT_WAITING&&agent_state!=KUROCAT_AGENT_ERROR){show_frame(pose_frame());return;}
    elapsed+=50;
    unsigned interval=typing?(agent_state==KUROCAT_AGENT_WORKING?80:180-(wpm>120?120:wpm)):150;
    if(elapsed<interval)return;
    elapsed=0;phase=(phase+1)%120;show_frame(pose_frame());lv_obj_invalidate(monitor_surface);
}
lv_obj_t *kurocat_layout_create(lv_obj_t *parent, bool daylight) {
    light=daylight;phase=wpm=0;live=false;elapsed=0;quota_checked_at=lv_tick_get();agent_state=kurocat_agent_status_get();
    root=lv_obj_create(parent);lv_obj_remove_style_all(root);lv_obj_set_size(root,280,240);
    lv_obj_remove_flag(root,LV_OBJ_FLAG_SCROLLABLE|LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_bg_color(root,lv_color_hex(light?0xF8F4E8:0x20252D),0);
    lv_obj_set_style_bg_opa(root,LV_OPA_COVER,0);lv_obj_add_event_cb(root,draw_room,LV_EVENT_DRAW_MAIN,NULL);
    monitor_surface=lv_obj_create(root);lv_obj_remove_style_all(monitor_surface);
    lv_obj_set_pos(monitor_surface,202,45);lv_obj_set_size(monitor_surface,62,65);
    lv_obj_remove_flag(monitor_surface,LV_OBJ_FLAG_SCROLLABLE|LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_flag(monitor_surface,LV_OBJ_FLAG_USER_1);lv_obj_add_event_cb(monitor_surface,draw_monitor,LV_EVENT_DRAW_MAIN,NULL);
    scene=lv_image_create(root);lv_obj_remove_style_all(scene);lv_obj_set_pos(scene,60,32);
    lv_obj_set_size(scene,KUROCAT_FRAME_WIDTH,KUROCAT_FRAME_HEIGHT);
    lv_obj_remove_flag(scene,LV_OBJ_FLAG_SCROLLABLE|LV_OBJ_FLAG_CLICKABLE);lv_obj_add_flag(scene,LV_OBJ_FLAG_USER_1);
    frame_decoder=lv_image_decoder_create();lv_image_decoder_set_info_cb(frame_decoder,frame_info);
    lv_image_decoder_set_open_cb(frame_decoder,frame_open);lv_image_decoder_set_get_area_cb(frame_decoder,frame_area);
    displayed_frame=KUROCAT_FRAME_COUNT;show_frame(pose_frame());
    agent_label=text(85,12,114,&kurocat_text_12,status_color(),status_text());
    lv_obj_set_style_text_align(agent_label,LV_TEXT_ALIGN_CENTER,0);
    for(int i=0;i<2;i++) {
        int x=20+i*124;
        text(x+8,179,55,&kurocat_text_9,light?0x74806C:0xA8B4BF,i?"7天剩余":"5小时剩余");
        values[i]=text(x+64,174,39,&kurocat_digits_20,foreground(),"--");
        lv_obj_set_style_text_align(values[i],LV_TEXT_ALIGN_RIGHT,0);
        percents[i]=text(x+105,184,8,&kurocat_text_9,foreground(),"");
        resets[i]=text(x+8,208,99,&kurocat_text_9,light?0x7B8472:0x9FAFBC,"重置 --");
        bars[i]=lv_obj_create(root);lv_obj_remove_style_all(bars[i]);lv_obj_set_pos(bars[i],x+8,201);
        lv_obj_set_size(bars[i],1,3);lv_obj_set_style_radius(bars[i],2,0);
        lv_obj_set_style_bg_color(bars[i],lv_color_hex(i?(light?0x7EA5B5:0x9BB0C0):accent()),0);
        lv_obj_set_style_bg_opa(bars[i],LV_OPA_COVER,0);
        lv_obj_remove_flag(bars[i],LV_OBJ_FLAG_SCROLLABLE|LV_OBJ_FLAG_CLICKABLE);
    }
    weather_label=text(36,14,45,&kurocat_text_12,foreground(),"--°");
    prospector_clock_get(clock_text);
    lv_obj_set_style_text_align(weather_label,LV_TEXT_ALIGN_CENTER,0);
    refresh_weather();refresh_quota();motion_timer=lv_timer_create(animate,50,NULL);return root;
}
void kurocat_layout_update(const struct prospector_keyboard_data *data, const char *name) {
    (void)name;if(!root||!data)return;bool typing=live&&wpm;
    live=data->has_dynamic_data;wpm=data->wpm_value;
    if(typing!=(live&&wpm)){phase=0;elapsed=0;show_frame(pose_frame());}
}
void kurocat_layout_destroy(void) {
    if(motion_timer)lv_timer_delete(motion_timer);motion_timer=NULL;
    if(root)lv_obj_delete(root);lv_image_cache_drop(&frame_image);
    if(frame_decoder)lv_image_decoder_delete(frame_decoder);frame_decoder=NULL;
    displayed_frame=KUROCAT_FRAME_COUNT;root=scene=monitor_surface=NULL;
}
