/* SPDX-License-Identifier: MIT */
#pragma once
#include "prospector_layouts.h"
#define PROSPECTOR_LAYOUT_KUROCAT ((prospector_layout_t)13)
lv_obj_t *kurocat_layout_create(lv_obj_t *parent);
void kurocat_layout_update(const struct prospector_keyboard_data *data, const char *name);
void kurocat_layout_destroy(void);
