/* SPDX-License-Identifier: MIT
 * Native LVGL adaptation of qianyiai/KuroCat's black 2D skin.
 * Palette and character cues: KuroCat Contributors, MIT, see artwork/KuroCat-LICENSE.
 * WPM drives a typing animation, not a per-key event reconstruction.
 */
#include "kurocat_layout.h"
#include "agent_status.h"
#include "fonts_carrefinho.h"
#include "kurocat_frames.h"
#include <draw/lv_image_decoder_private.h>
#include <stdio.h>
#include <string.h>
LV_FONT_DECLARE(impact_16);
LV_FONT_DECLARE(industrial_numeric_32);
#define BG 0x20252D
#define LIME 0xD4F044
static lv_obj_t *root, *scene, *layer_label, *rate_label, *batteries[2], *mod_labels[4];
static lv_timer_t *motion_timer;
static lv_obj_t *agent_label;
static enum kurocat_agent_state agent_state;
static uint8_t wpm, modifiers, phase;
static bool live, initialized;
static uint32_t elapsed;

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
static void animate(lv_timer_t *timer) {
    (void)timer;
    enum kurocat_agent_state next = kurocat_agent_status_get();
    if (next != agent_state) {
        agent_state = next;
        elapsed = 0;
        phase = 0;
        const char *labels[] = {"", "THINKING", "WORKING", "WAITING", "DONE", "ERROR"};
        lv_label_set_text(agent_label, labels[next]);
        lv_obj_set_style_text_color(agent_label, lv_color_hex(next == KUROCAT_AGENT_ERROR ? 0xF18C8C : LIME), 0);
        show_frame(pose_frame());
    }
    bool typing = agent_state == KUROCAT_AGENT_WORKING || (agent_state == KUROCAT_AGENT_IDLE && live && wpm);
    bool celebration = agent_state == KUROCAT_AGENT_DONE && phase < 7;
    if (!typing && !celebration && agent_state != KUROCAT_AGENT_THINKING &&
        agent_state != KUROCAT_AGENT_WAITING && agent_state != KUROCAT_AGENT_ERROR) {
        show_frame(pose_frame());
        return;
    }
    elapsed += 50;
    unsigned interval = typing ? (agent_state == KUROCAT_AGENT_WORKING ? 80 : 180 - (wpm > 120 ? 120 : wpm)) : 150;
    if (celebration) interval = 150;
    if (elapsed < interval) return;
    elapsed = 0;
    phase = (phase + 1) % 120;
    show_frame(pose_frame());
}
lv_obj_t *kurocat_layout_create(lv_obj_t *parent) {
    root = lv_obj_create(parent);
    lv_obj_remove_style_all(root);
    lv_obj_set_size(root, 280, 240);
    lv_obj_remove_flag(root, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_bg_color(root, lv_color_hex(BG), 0);
    lv_obj_set_style_bg_opa(root, LV_OPA_COVER, 0);
    layer_label = text(24, 17, 78, &FG_Medium_20, 0xEDF0E8, "BASE");
    rate_label = text(193, 12, 62, &industrial_numeric_32, LIME, "0");
    lv_obj_set_style_text_align(rate_label, LV_TEXT_ALIGN_RIGHT, 0);
    agent_label = text(105, 24, 83, &lv_font_montserrat_12, LIME, "");
    scene = lv_image_create(root);
    lv_obj_remove_style_all(scene);
    lv_obj_set_pos(scene, 24, 43);
    lv_obj_set_size(scene, KUROCAT_FRAME_WIDTH, KUROCAT_FRAME_HEIGHT);
    lv_obj_remove_flag(scene, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_flag(scene, LV_OBJ_FLAG_USER_1);
    frame_decoder = lv_image_decoder_create();
    lv_image_decoder_set_info_cb(frame_decoder, frame_info);
    lv_image_decoder_set_open_cb(frame_decoder, frame_open);
    lv_image_decoder_set_get_area_cb(frame_decoder, frame_area);
    displayed_frame = KUROCAT_FRAME_COUNT;
    show_frame(0);
    text(219, 48, 35, &impact_16, 0xA6AFB7, "WPM");
    batteries[0] = text(26, 188, 103, &FG_Medium_20, 0xA6AFB7, "L --");
    batteries[1] = text(159, 188, 95, &FG_Medium_20, 0xA6AFB7, "R --");
    const char *tags[] = {"CMD", "OPT", "CTRL", "SHIFT"};
    for (int i = 0; i < 4; i++) {
        mod_labels[i] = text(26 + i * 57, 216, 52, &impact_16, 0x6C7883, tags[i]);
        lv_obj_set_style_text_align(mod_labels[i], LV_TEXT_ALIGN_CENTER, 0);
    }
    initialized = false;
    phase = wpm = modifiers = 0;
    agent_state = KUROCAT_AGENT_IDLE;
    elapsed = 0;
    live = false;
    motion_timer = lv_timer_create(animate, 50, NULL);
    return root;
}
void kurocat_layout_update(const struct prospector_keyboard_data *data, const char *name) {
    if (!root || !data) return;
    const char *layer_name = name && *name ? name : "BASE";
    if (strcmp(lv_label_get_text(layer_label), layer_name)) lv_label_set_text(layer_label, layer_name);
    bool was_typing = live && wpm;
    live = data->has_dynamic_data;
    if (!initialized || wpm != data->wpm_value) {
        wpm = data->wpm_value;
        char value[8];
        snprintf(value, sizeof(value), "%u", wpm);
        lv_label_set_text(rate_label, value);
    }
    if (was_typing != (live && wpm)) {
        phase = 0;
        elapsed = 0;
        show_frame(pose_frame());
    }
    for (int i = 0; i < 2; i++) {
        unsigned level = i ? data->peripheral_battery[0] : data->battery_level;
        char value[12];
        if (live && level > 0 && level <= 100) snprintf(value, sizeof(value), "%c %u%%", i ? 'R' : 'L', level);
        else snprintf(value, sizeof(value), "%c --", i ? 'R' : 'L');
        if (strcmp(value, lv_label_get_text(batteries[i]))) lv_label_set_text(batteries[i], value);
    }
    const uint8_t masks[] = {0x88, 0x44, 0x11, 0x22};
    for (int i = 0; i < 4; i++) {
        if (!initialized || (modifiers & masks[i]) != (data->modifier_flags & masks[i]))
            lv_obj_set_style_text_color(mod_labels[i], lv_color_hex(data->modifier_flags & masks[i] ? LIME : 0x6C7883), 0);
    }
    modifiers = data->modifier_flags;
    initialized = true;
}
void kurocat_layout_destroy(void) {
    if (motion_timer) lv_timer_delete(motion_timer);
    motion_timer = NULL;
    if (root) lv_obj_delete(root);
    lv_image_cache_drop(&frame_image);
    if (frame_decoder) lv_image_decoder_delete(frame_decoder);
    frame_decoder = NULL;
    displayed_frame = KUROCAT_FRAME_COUNT;
    root = scene = NULL;
}
