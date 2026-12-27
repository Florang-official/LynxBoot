/* graphical boot menu */
#include "boot.h"
static uint8_t font[4096];
static Fb fb;

static void rect(int x, int y, int w, int h, uint32_t c) {
    for (int j = y; j < y + h; j++) {
        uint32_t *row = (uint32_t *)(uintptr_t)(fb.addr + j * fb.pitch);
        for (int i = x; i < x + w; i++) row[i] = c;
    }
}
static void text(int x, int y, const char *s, uint32_t c, int zoom) {
    for (; *s; s++, x += 8 * zoom)
        for (int r = 0; r < 16; r++)
            for (int b = 0; b < 8; b++)
                if (font[(uint8_t)*s * 16 + r] & (0x80 >> b))
                    rect(x + b * zoom, y + r * zoom, zoom, zoom, c);
}
static void draw(const char *title, const char *const *names, int n, int sel) {
    int w = fb.w, h = fb.h, bw = 640, x = (w - bw) / 2;
    for (int y = 0; y < h; y++) rect(0, y, w, 1, 0x0A1020 + (uint32_t)(y * 60 / h));
    text((w - str_len(title) * 24) / 2, 90, title, 0xFFFFFF, 3);
    rect(x - 2, 178, bw + 4, n * 40 + 20, 0x5070A0);
    rect(x, 180, bw, n * 40 + 16, 0x101828);
    for (int i = 0; i < n; i++) {
        if (i == sel) rect(x + 8, 188 + i * 40, bw - 16, 40, 0x3060C0);
        text(x + 24, 192 + i * 40, names[i], i == sel ? 0xFFFFFF : 0xB0B8C8, 2);
    }
    text(x, h - 90, "Arrows = select   Enter = boot   c = shell", 0x8090B0, 1);
}
/* returns entry index, -1 = shell, -2 = no graphics */
int gui_menu(const char *title, const char *const *names, int n, int sel, int timeout) {
    if (vbe_set(1024, 768, &fb) || fb.w < 640 || fb.h < 600) { text_mode(); return -2; }
    hw_font(font);
    draw(title, names, n, sel);
    int bar = 640, x = ((int)fb.w - bar) / 2, y = fb.h - 120, left = timeout;
    while (left > 0) {
        rect(x, y, bar, 6, 0x202838);
        rect(x, y, bar * left / timeout, 6, 0x60A0FF);
        if (key_wait(1)) break;
        left--;
    }
    if (timeout >= 0 && left <= 0) return sel;
    rect(x, y, bar, 6, 0x0A1040);
    for (;;) {
        int k = key_get(), c = k & 0xFF, sc = k >> 8;
        if (c == '\r') return sel;
        if (c == 'c') return -1;
        if (c >= '1' && c < '1' + n) return c - '1';
        if (sc == 0x48) sel = (sel + n - 1) % n;
        else if (sc == 0x50) sel = (sel + 1) % n;
        else continue;
        draw(title, names, n, sel);
    }
}
