/* SPDX-License-Identifier: MIT */
#pragma once
#include "prospector_layouts.h"
#define PROSPECTOR_LAYOUT_KUROCAT ((prospector_layout_t)13)
#define PROSPECTOR_LAYOUT_KUROCAT_LIGHT ((prospector_layout_t)14)
lv_obj_t *kurocat_layout_create(lv_obj_t *parent, bool daylight);
void kurocat_layout_update(const struct prospector_keyboard_data *data, const char *name);
void kurocat_layout_destroy(void);
