// Read-only framebuffer capture. Never changes the display mode or pixels.
#define _GNU_SOURCE
#include <fcntl.h>
#include <linux/fb.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <unistd.h>

static int valid(const struct fb_var_screeninfo *v, const struct fb_fix_screeninfo *f) {
    if (v->bits_per_pixel != 32 || !v->xres || !v->yres || v->xres > 4096 || v->yres > 4096 ||
        !f->smem_len || f->smem_len > 64U * 1024U * 1024U ||
        (uint64_t)v->xoffset + v->xres > v->xres_virtual ||
        (uint64_t)v->yoffset + v->yres > v->yres_virtual ||
        ((uint64_t)v->xoffset + v->xres) * 4 > f->line_length ||
        ((uint64_t)v->yoffset + v->yres) * f->line_length > f->smem_len) return 0;
    const struct fb_bitfield channels[] = {v->red, v->green, v->blue};
    for (int i = 0; i < 3; ++i)
        if (!channels[i].length || channels[i].length > 16 || channels[i].msb_right ||
            channels[i].offset + channels[i].length > 32) return 0;
    return 1;
}
static unsigned char component(uint32_t pixel, struct fb_bitfield field) {
    uint32_t mask = (1U << field.length) - 1;
    return (unsigned char)((((pixel >> field.offset) & mask) * 255U + mask / 2) / mask);
}
static int save(const unsigned char *pixels, const struct fb_var_screeninfo *v,
                const struct fb_fix_screeninfo *f) {
    if (!valid(v, f)) return -1;
    FILE *raw = fopen("diagnostic-frame.raw.tmp", "wb");
    if (!raw) return -1;
    int raw_ok = fwrite(pixels, 1, f->smem_len, raw) == f->smem_len;
    if (fclose(raw)) raw_ok = 0;
    if (!raw_ok || rename("diagnostic-frame.raw.tmp", "diagnostic-frame.raw")) return -1;
    FILE *image = fopen("diagnostic-frame.ppm.tmp", "wb");
    if (!image) return -1;
    int ok = fprintf(image, "P6\n%u %u\n255\n", v->xres, v->yres) > 0;
    unsigned char *row = malloc((size_t)v->xres * 3);
    if (!row) { fclose(image); return -1; }
    for (uint32_t y = 0; ok && y < v->yres; ++y) {
        const unsigned char *src = pixels + (size_t)(y + v->yoffset) * f->line_length + v->xoffset * 4;
        for (uint32_t x = 0; x < v->xres; ++x) {
            uint32_t pixel;
            memcpy(&pixel, src + x * 4, 4);
            row[x * 3] = component(pixel, v->red);
            row[x * 3 + 1] = component(pixel, v->green);
            row[x * 3 + 2] = component(pixel, v->blue);
        }
        ok = fwrite(row, 3, v->xres, image) == v->xres;
    }
    free(row);
    if (fclose(image)) ok = 0;
    if (!ok || rename("diagnostic-frame.ppm.tmp", "diagnostic-frame.ppm")) return -1;
    FILE *metadata = fopen("diagnostic-frame.json.tmp", "w");
    if (!metadata) return -1;
    ok = fprintf(metadata,
        "{\"width\":%u,\"height\":%u,\"virtual_width\":%u,\"virtual_height\":%u,"
        "\"xoffset\":%u,\"yoffset\":%u,\"stride\":%u,\"bpp\":%u,\"rotation\":%u,"
        "\"smem_len\":%u,\"red_offset\":%u,\"green_offset\":%u,\"blue_offset\":%u,"
        "\"red_length\":%u,\"green_length\":%u,\"blue_length\":%u,"
        "\"alpha_offset\":%u,\"alpha_length\":%u,\"visual\":%u,\"grayscale\":%u}\n",
        v->xres, v->yres, v->xres_virtual, v->yres_virtual, v->xoffset, v->yoffset,
        f->line_length, v->bits_per_pixel, v->rotate, f->smem_len,
        v->red.offset, v->green.offset, v->blue.offset,
        v->red.length, v->green.length, v->blue.length,
        v->transp.offset, v->transp.length, f->visual, v->grayscale) > 0;
    if (fclose(metadata)) ok = 0;
    return ok ? rename("diagnostic-frame.json.tmp", "diagnostic-frame.json") : -1;
}
int main(int argc, char **argv) {
    struct fb_var_screeninfo v = {0};
    struct fb_fix_screeninfo f = {0};
    if (argc == 2 && !strcmp(argv[1], "--self-test")) {
        v.xres = 2; v.yres = 1; v.xres_virtual = 4; v.yres_virtual = 2;
        v.xoffset = 1; v.yoffset = 1; v.bits_per_pixel = 32;
        v.red.offset = 16; v.green.offset = 8; v.blue.offset = 0;
        v.red.length = v.green.length = v.blue.length = 8;
        f.line_length = 16; f.smem_len = 32;
        unsigned char data[32] = {0};
        uint32_t red = 0x00ff0000, green = 0x0000ff00;
        memcpy(data + 20, &red, 4); memcpy(data + 24, &green, 4);
        if (save(data, &v, &f)) return 1;
        v.yoffset = 2;
        if (valid(&v, &f)) return 1;
        v.yoffset = 1; f.line_length = 8;
        return valid(&v, &f) ? 1 : 0;
    }
    int fd = open("/dev/fb0", O_RDONLY | O_CLOEXEC);
    if (fd < 0 || ioctl(fd, FBIOGET_VSCREENINFO, &v) || ioctl(fd, FBIOGET_FSCREENINFO, &f) ||
        f.type != FB_TYPE_PACKED_PIXELS || !valid(&v, &f)) {
        fputs("Display diagnostic: unsupported or unreadable framebuffer\n", stderr);
        if (fd >= 0) close(fd);
        return 2;
    }
    const unsigned char *mapped = mmap(NULL, f.smem_len, PROT_READ, MAP_SHARED, fd, 0);
    if (mapped == MAP_FAILED) { close(fd); return 2; }
    unsigned char *copy = malloc(f.smem_len);
    if (!copy) { munmap((void *)mapped, f.smem_len); close(fd); return 2; }
    memcpy(copy, mapped, f.smem_len);
    munmap((void *)mapped, f.smem_len);
    close(fd);
    int result = save(copy, &v, &f);
    free(copy);
    if (result) { fputs("Display diagnostic: could not save capture\n", stderr); return 2; }
    unlink("diagnostics.enable");
    fputs("Display diagnostic: read-only capture saved\n", stderr);
    return 0;
}
