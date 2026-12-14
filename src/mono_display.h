// GPL-3.0-or-later. Ordered monochrome conversion for the Clara BW framebuffer.
#pragma once
#include <stddef.h>
#include <stdint.h>
// Coordinates are absolute so splitting a redraw never changes the pattern.
static inline void kobochess_mono(uint8_t *pixels, size_t stride,
                                 int left, int top, int width, int height) {
    static const uint8_t bayer[4][4] = {
        {0, 8, 2, 10}, {12, 4, 14, 6}, {3, 11, 1, 9}, {15, 7, 13, 5}
    };
    for (int y = top; y < top + height; ++y) {
        uint8_t *p = pixels + (size_t)y * stride + (size_t)left * 4;
        for (int x = left; x < left + width; ++x, p += 4) {
            // Chess output is grayscale. RGB/BGR channel ordering is immaterial.
            unsigned gray = ((unsigned)p[0] + p[1] + p[2]) / 3;
            uint8_t value = gray > (unsigned)bayer[y & 3][x & 3] * 16 + 7 ? 255 : 0;
            p[0] = p[1] = p[2] = value;
            p[3] = 255;
        }
    }
}
