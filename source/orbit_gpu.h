/* SPDX-License-Identifier: MIT
 * Orbit compositor: EGL/GLES2 texture presentation inspired by the public
 * NUPlay Aurora architecture, with original Orbit shaders and existing art.
 * No external UI assets or renderer source copied. */
#pragma once
#include <stdbool.h>
#include <stdint.h>
bool orbit_gpu_init(void);
bool orbit_gpu_present(const uint32_t *pixels,float transition,float seconds,bool animate);
void orbit_gpu_scene(int kind);
void orbit_gpu_theme(int tab);
void orbit_gpu_launch(float x,float y,float w,float h);
void orbit_gpu_focus(float x,float y,float w,float h,float radius);
void orbit_gpu_close(void);

bool orbit_gpu_capture(uint32_t *rgba);
