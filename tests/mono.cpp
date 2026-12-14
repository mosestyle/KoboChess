#include "mono_display.h"
#include <array>
#include <cstdio>
#include <cstdlib>
static void check(bool ok) { if (!ok) std::abort(); }
int main() {
    constexpr size_t stride = 16 * 4 + 8;
    std::array<uint8_t, stride * 12> image, tiled;
    for (unsigned gray = 0; gray < 256; ++gray) {
        image.fill(42);
        for (int y = 0; y < 12; ++y) for (int x = 0; x < 16; ++x) {
            auto p = image.data() + y * stride + x * 4;
            p[0] = p[1] = p[2] = gray; p[3] = 71;
        }
        tiled = image;
        kobochess_mono(image.data(), stride, 0, 0, 16, 12);
        kobochess_mono(tiled.data(), stride, 0, 0, 5, 12);
        kobochess_mono(tiled.data(), stride, 5, 0, 11, 7);
        kobochess_mono(tiled.data(), stride, 5, 7, 11, 5);
        check(image == tiled);
        for (int y = 0; y < 12; ++y) {
            for (int x = 0; x < 16; ++x) {
                auto p = image.data() + y * stride + x * 4;
                check((p[0] == 0 || p[0] == 255) && p[0] == p[1] && p[1] == p[2] && p[3] == 255);
                if (gray == 0 || gray == 255) check(p[0] == gray);
            }
            for (size_t n = 64; n < stride; ++n) check(image[y * stride + n] == 42);
        }
    }
    puts("PASS all 256 gray levels, opaque bitonal pixels, stable tiled redraws and padded stride");
}
