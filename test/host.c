/* host test: ISO from a file, keys from stdin */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "boot.h"
void kmain(int, int);
static FILE *iso;
static uint8_t ram[64 << 20];
int gui_menu(const char *t, const char *const *n, int c, int s, int o) { (void)t; (void)n; (void)c; (void)s; (void)o; return -2; }
void hw_init(int d, int u) { (void)d; (void)u; }
void con_putc(char c) { putchar(c); }
void con_clear(void) {}
void con_color(int a) { (void)a; }
void text_mode(void) {}
int key_get(void) { int c = getchar(); if (c == EOF) exit(0); return c == '\n' ? '\r' : c; }
int key_wait(int s) { (void)s; return getenv("KEY") != NULL; }
int disk_read(uint32_t l, void *b) { return fseek(iso, l * 2048L, SEEK_SET) || fread(b, 1, 2048, iso) != 2048; }
void phys_write(uint32_t d, const void *s, uint32_t n) { memcpy(ram + d, s, n); }
void phys_zero(uint32_t d, uint32_t n) { memset(ram + d, 0, n); }
uint32_t mem_top(void) { return sizeof ram; }
uint32_t mem_low_kb(void) { return 639; }
int hw_mmap(Mem *m, int max) { (void)max; *m = (Mem){0x100000, 0, 63 << 20, 0, 1}; return 1; }
int hw_rsdp(uint8_t *o) { (void)o; return 0; }
int vbe_set(int w, int h, Fb *f) { printf("VBE %dx%d\n", w, h); *f = (Fb){0xE0000000, w * 4, w, h, 32, 16, 8, 8, 8, 0, 8}; return 0; }
void hw_reboot(void) { exit(0); }
void hw_halt(void) { exit(0); }
void hw_jump(uint32_t e, uint32_t a, uint32_t magic) {
    uint32_t *i = (uint32_t *)(ram + a);
    printf("START entry=0x%x magic=%x\n", e, magic);
    if (magic == 0x2BADB002) printf("mb1 flags=%x cmd=%s mods=%u\n", i[0], (char *)ram + i[4], i[5]);
    else for (uint32_t o = 8; o < i[0]; ) {
        uint32_t *t = (uint32_t *)(ram + a + o);
        printf("  tag %u size %u\n", t[0], t[1]);
        if (!t[0]) break;
        o += (t[1] + 7) & ~7u;
    }
    exit(0);
}
int main(int c, char **v) { (void)c; iso = fopen(v[1], "rb"); if (!iso) return 1; kmain(0, 0); }
int hw_has_long(void) { return 1; }
void hw_jump16(void) { printf("START16 %02x%02x\n", ram[0x20000], ram[0x20001]); exit(0); }
void hw_jump64(uint32_t e, uint32_t a, uint32_t m) { (void)a; printf("START64 entry=0x%x magic=%x pd1=%x\n", e, m, *(uint32_t *)(ram + 0x72008)); exit(0); }
int hw_bios_disk(int n) { return 0x80 + n; }
int disk_read_sector(int d, uint32_t l, void *b) {
    const char *p = getenv("HDD");
    FILE *h = p && d == 0x80 ? fopen(p, "rb") : NULL;
    if (!h) return -1;
    int bad = fseek(h, l * 512L, SEEK_SET) || fread(b, 1, 512, h) != 512;
    fclose(h);
    return bad;
}
int hw_chainload(int d) { printf("CHAIN hd%d\n", d); return -1; }
