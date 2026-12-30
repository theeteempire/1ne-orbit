// SPDX-License-Identifier: MIT
#pragma once
#include <stdint.h>
#include <stddef.h>
#define REMOTE_WIDTH 640u
#define REMOTE_HEIGHT 360u
#define REMOTE_RGB_SIZE (REMOTE_WIDTH*REMOTE_HEIGHT*3u)
void remote_downsample(unsigned char* rgb,const uint32_t* pixels,unsigned stride);
unsigned char* remote_png_encode(const unsigned char* rgb,size_t* size);
