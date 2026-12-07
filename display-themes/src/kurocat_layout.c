/* SPDX-License-Identifier: MIT
 * Native LVGL adaptation of qianyiai/KuroCat's black 2D skin.
 * Palette and character cues: KuroCat Contributors, MIT, see artwork/KuroCat-LICENSE.
 * WPM drives a typing animation, not a per-key event reconstruction.
 */
#include "kurocat_layout.h"
#include "fonts_carrefinho.h"
#include <draw/lv_draw_triangle.h>
#include <stdio.h>
#include <string.h>
LV_FONT_DECLARE(impact_16);
LV_FONT_DECLARE(industrial_numeric_32);
#define BG 0x20252D
#define FUR 0x141314
#define LIME 0xD4F044
static lv_obj_t *root, *scene, *layer_label, *rate_label, *batteries[2], *mod_labels[4];
static lv_timer_t *motion_timer;
static uint8_t wpm, modifiers, phase;
static bool live, initialized;
static uint32_t elapsed;

static void rectangle(lv_layer_t *layer, int x, int y, int width, int height,
                      uint32_t color, int radius) {
    lv_draw_rect_dsc_t style;
    lv_draw_rect_dsc_init(&style);
    style.bg_color = lv_color_hex(color);
    style.bg_opa = LV_OPA_COVER;
    style.radius = radius;
    lv_area_t area = {x, y, x + width - 1, y + height - 1};
    lv_draw_rect(layer, &style, &area);
}
static void stroke(lv_layer_t *layer, int x, int y, int end_x, int end_y,
                   uint32_t color, int width) {
    lv_draw_line_dsc_t style;
    lv_draw_line_dsc_init(&style);
    style.p1 = (lv_point_precise_t){x, y};
    style.p2 = (lv_point_precise_t){end_x, end_y};
    style.color = lv_color_hex(color);
    style.width = width;
    style.opa = LV_OPA_COVER;
    style.round_start = style.round_end = true;
    lv_draw_line(layer, &style);
}
static void ear(lv_layer_t *layer, int x, bool right) {
    lv_draw_triangle_dsc_t style;
    lv_draw_triangle_dsc_init(&style);
    style.p[0] = (lv_point_precise_t){x, 79};
    style.p[1] = (lv_point_precise_t){x + (right ? 28 : 4), 47};
    style.p[2] = (lv_point_precise_t){x + 32, 83};
    style.bg_color = lv_color_hex(FUR);
    style.bg_opa = LV_OPA_COVER;
    lv_draw_triangle(layer, &style);
}
static void draw_cat(lv_event_t *event) {
    lv_layer_t *layer = lv_event_get_layer(event);
    /* A dark silhouette, upright ears and chartreuse eyes follow the original skin. */
    rectangle(layer, 54, 157, 173, 15, 0x181D24, 8);
    stroke(layer, 194, 137, 219, 128, FUR, 12);
    stroke(layer, 219, 128, 228, 111, FUR, 10);
    rectangle(layer, 83, 91, 116, 75, FUR, 38);
    ear(layer, 83, false);
    ear(layer, 165, true);
    rectangle(layer, 79, 62, 123, 79, FUR, 32);
    rectangle(layer, 94, 86, 30, 20, LIME, 10);
    rectangle(layer, 157, 86, 30, 20, LIME, 10);
    rectangle(layer, 107, 87, 5, 18, 0x0E0E10, 2);
    rectangle(layer, 170, 87, 5, 18, 0x0E0E10, 2);
    for (int i = 0; i < 3; i++) {
        stroke(layer, 92, 111 + i * 4, 77, 112 + i * 5, 0x777B82, 1);
        stroke(layer, 187, 111 + i * 4, 202, 112 + i * 5, 0x777B82, 1);
    }
    /* Keyboard and palm positions are decorative; there are no invented key labels. */
    rectangle(layer, 48, 155, 184, 26, 0x0D1116, 6);
    rectangle(layer, 51, 157, 178, 20, 0x34404A, 4);
    for (int row = 0; row < 2; row++) {
        for (int col = 0; col < 14; col++) {
            uint32_t color = live && wpm && col == (phase ? 10 : 3) ? LIME : 0x65717A;
            rectangle(layer, 57 + col * 12, 160 + row * 7, 9, 4, color, 1);
        }
    }
    int left_y = live && wpm && phase == 0 ? 145 : 136;
    int right_y = live && wpm && phase == 1 ? 145 : 136;
    stroke(layer, 105, 127, 95, left_y, FUR, 19);
    stroke(layer, 175, 127, 185, right_y, FUR, 19);
    rectangle(layer, 81, left_y, 31, 17, FUR, 8);
    rectangle(layer, 168, right_y, 31, 17, FUR, 8);
    stroke(layer, 88, left_y + 11, 104, left_y + 11, 0x66696E, 1);
    stroke(layer, 175, right_y + 11, 191, right_y + 11, 0x66696E, 1);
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
    if (!live || !wpm) return;
    elapsed += 50;
    unsigned interval = 380 - (wpm > 150 ? 150 : wpm) * 2;
    if (elapsed < interval) return;
    elapsed = 0;
    phase ^= 1;
    lv_obj_invalidate(scene);
}
lv_obj_t *kurocat_layout_create(lv_obj_t *parent) {
    root = lv_obj_create(parent);
    lv_obj_remove_style_all(root);
    lv_obj_set_size(root, 280, 240);
    lv_obj_remove_flag(root, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_bg_color(root, lv_color_hex(BG), 0);
    lv_obj_set_style_bg_opa(root, LV_OPA_COVER, 0);
    layer_label = text(24, 17, 145, &FG_Medium_20, 0xEDF0E8, "BASE");
    rate_label = text(193, 12, 62, &industrial_numeric_32, LIME, "0");
    lv_obj_set_style_text_align(rate_label, LV_TEXT_ALIGN_RIGHT, 0);
    text(219, 48, 35, &impact_16, 0xA6AFB7, "WPM");
    scene = lv_obj_create(root);
    lv_obj_remove_style_all(scene);
    lv_obj_set_pos(scene, 46, 46);
    lv_obj_set_size(scene, 188, 137);
    lv_obj_remove_flag(scene, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_flag(scene, LV_OBJ_FLAG_USER_1);
    lv_obj_add_event_cb(scene, draw_cat, LV_EVENT_DRAW_MAIN, NULL);
    batteries[0] = text(26, 188, 103, &FG_Medium_20, 0xA6AFB7, "L --");
    batteries[1] = text(159, 188, 95, &FG_Medium_20, 0xA6AFB7, "R --");
    const char *tags[] = {"CMD", "OPT", "CTRL", "SHIFT"};
    for (int i = 0; i < 4; i++) {
        mod_labels[i] = text(26 + i * 57, 216, 52, &impact_16, 0x6C7883, tags[i]);
        lv_obj_set_style_text_align(mod_labels[i], LV_TEXT_ALIGN_CENTER, 0);
    }
    initialized = false;
    phase = wpm = modifiers = 0;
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
        lv_obj_invalidate(scene);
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
    root = scene = NULL;
}
