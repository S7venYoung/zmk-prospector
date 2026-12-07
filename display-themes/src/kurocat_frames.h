/* SPDX-License-Identifier: MIT */
#pragma once
#include <stdint.h>
#include <stddef.h>
#define KUROCAT_FRAME_WIDTH 232
#define KUROCAT_FRAME_HEIGHT 151
#define KUROCAT_FRAME_COUNT 38
struct kurocat_frame { const uint8_t *runs; size_t size; };
extern const uint8_t kurocat_palette[1024];
extern const uint8_t kurocat_base[KUROCAT_FRAME_WIDTH * KUROCAT_FRAME_HEIGHT];
extern const struct kurocat_frame kurocat_frames[KUROCAT_FRAME_COUNT];
