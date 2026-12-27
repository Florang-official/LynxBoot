#include "boot.h"
struct regs { uint32_t eax, ebx, ecx, edx, esi, edi; uint16_t es, ds; uint32_t flags; };
void bios_call(int n, struct regs *r);
void kernel_jump(uint32_t entry, uint32_t info, uint32_t magic);
void long_jump(uint32_t entry, uint32_t info, uint32_t magic);
void real_jump(void);
void chain_jump(int disk);
static uint8_t drive, usb, color = 7;
#define BOUNCE 0x80000u        /* segment 0x8000, for BIOS calls */
#define VGA ((volatile uint16_t *)0xB8000)

static inline void outb(uint16_t p, uint8_t v) { __asm__ volatile("outb %0,%1" : : "a"(v), "Nd"(p)); }
static int pos;
#define BLANK (color << 8 | 0x20)
static void cursor(void) { outb(0x3D4, 14); outb(0x3D5, pos >> 8); outb(0x3D4, 15); outb(0x3D5, pos & 255); }
void con_clear(void) { for (int i = 0; i < 2000; i++) VGA[i] = BLANK; pos = 0; cursor(); }
void con_putc(char c) {
    if (c == '\n') pos += 80 - pos % 80;
    else if (c == '\b') { if (pos) pos--; }
    else VGA[pos++] = color << 8 | (uint8_t)c;
    if (pos >= 2000) {
        for (int i = 0; i < 1920; i++) VGA[i] = VGA[i + 80];
        for (int i = 1920; i < 2000; i++) VGA[i] = BLANK;
        pos -= 80;
    }
    cursor();
}
static struct regs call(int n, uint32_t ax, uint32_t bx, uint32_t cx, uint32_t dx) {
    struct regs r = {0};
    r.eax = ax; r.ebx = bx; r.ecx = cx; r.edx = dx;
    bios_call(n, &r);
    return r;
}
int key_get(void) { return call(0x16, 0, 0, 0, 0).eax & 0xFFFF; }
static uint32_t ticks(void) { struct regs r = call(0x1A, 0, 0, 0, 0); return (r.ecx & 0xFFFF) << 16 | (r.edx & 0xFFFF); }
int key_wait(int sec) {
    uint32_t start = ticks();
    do { if (!(call(0x16, 0x100, 0, 0, 0).flags & 0x40)) return 1; }
    while (ticks() - start < (uint32_t)sec * 18);
    return 0;
}
void phys_write(uint32_t d, const void *s, uint32_t n) { uint8_t *a = (uint8_t *)d; const uint8_t *b = s; while (n--) *a++ = *b++; }
void phys_zero(uint32_t d, uint32_t n) { uint8_t *a = (uint8_t *)d; while (n--) *a++ = 0; }

int disk_read(uint32_t lba, void *buf) {
    uint8_t *dap = (uint8_t *)(BOUNCE + 2048);
    for (int t = 0; t < 3; t++) {
        dap[0] = 16; dap[1] = 0;
        uint32_t mul = usb ? 4 : 1;
        *(uint16_t *)(dap + 2) = mul;          /* CD 2048 B, USB 4x512 B */
        *(uint32_t *)(dap + 4) = BOUNCE >> 4 << 16;
        *(uint32_t *)(dap + 8) = lba * mul;
        *(uint32_t *)(dap + 12) = 0;
        struct regs r = {0};
        r.eax = 0x4200; r.edx = drive; r.ds = BOUNCE >> 4; r.esi = 2048;
        bios_call(0x13, &r);
        if (!(r.flags & 1)) { phys_write((uint32_t)buf, (void *)BOUNCE, 2048); return 0; }
    }
    return -1;
}
uint32_t mem_top(void) {                        /* end of contiguous RAM from 1 MB */
    struct regs r = call(0x15, 0xE801, 0, 0, 0);
    if (r.flags & 1) return 0x100000;
    uint32_t lo = r.eax & 0xFFFF, hi = r.ebx & 0xFFFF;
    if (!lo) lo = r.ecx & 0xFFFF, hi = r.edx & 0xFFFF;
    return 0x100000 + lo * 1024 + (lo >= 15360 ? hi * 65536 : 0);
}
void hw_reboot(void) { outb(0x64, 0xFE); hw_halt(); }
void hw_halt(void) { for (;;) __asm__ volatile("cli; hlt"); }

void con_color(int a) { color = a; }
void hw_init(int d, int u) { drive = d; usb = u; }
uint32_t mem_low_kb(void) { return call(0x12, 0, 0, 0, 0).eax & 0xFFFF; }
int hw_mmap(Mem *m, int max) {
    int n = 0; uint32_t next = 0;
    do {
        struct regs r = {0};
        r.eax = 0xE820; r.ebx = next; r.ecx = 20; r.edx = 0x534D4150;
        r.es = BOUNCE >> 4; r.edi = 0;
        bios_call(0x15, &r);
        if ((r.flags & 1) || r.eax != 0x534D4150) break;
        phys_write((uint32_t)&m[n++], (void *)BOUNCE, 20);
        next = r.ebx;
    } while (next && n < max);
    return n;
}
static int scan_rsdp(uint32_t from, uint32_t to, uint8_t out[36]) {
    for (uint32_t a = from; a < to; a += 16) {
        const uint8_t *p = (const uint8_t *)a;
        uint8_t sum = 0; int i;
        for (i = 0; i < 8 && p[i] == (uint8_t)"RSD PTR "[i]; i++) {}
        if (i < 8) continue;
        for (i = 0; i < 20; i++) sum += p[i];
        if (sum) continue;
        phys_write((uint32_t)out, p, 36);
        return 1;
    }
    return 0;
}
int hw_rsdp(uint8_t out[36]) {
    uint32_t ebda = (uint32_t)*(volatile uint16_t *)0x40E << 4;
    return (ebda >= 0x80000 && scan_rsdp(ebda, ebda + 1024, out)) || scan_rsdp(0xE0000, 0x100000, out);
}
/* VBE: info na 0x81000, mode info na 0x81200 */
static uint16_t w16(uint32_t a) { return *(volatile uint16_t *)a; }
static uint8_t w8(uint32_t a) { return *(volatile uint8_t *)a; }
static uint32_t vbe(uint32_t ax, uint32_t bx, uint32_t cx, uint32_t off) {
    struct regs r = {0};
    r.eax = ax; r.ebx = bx; r.ecx = cx; r.es = BOUNCE >> 4; r.edi = off;
    bios_call(0x10, &r);
    return r.eax & 0xFFFF;
}
void text_mode(void) { call(0x10, 3, 0, 0, 0); con_clear(); }
int vbe_set(int w, int h, Fb *fb) {
    static uint16_t modes[256];
    phys_write(BOUNCE + 4096, "VBE2", 4);
    if (vbe(0x4F00, 0, 0, 4096) != 0x4F) return -1;
    uint32_t list = ((uint32_t)w16(BOUNCE + 4096 + 16) << 4) + w16(BOUNCE + 4096 + 14);
    int n = 0;
    while (n < 256 && w16(list + 2 * n) != 0xFFFF) { modes[n] = w16(list + 2 * n); n++; }
    /* pick the largest 32-bit mode that fits in w x h */
    uint32_t m = BOUNCE + 4608, area = 0;
    int best = -1;
    for (int i = 0; i < n; i++) {
        if (vbe(0x4F01, 0, modes[i], 4608) != 0x4F) continue;
        uint32_t mw = w16(m + 18), mh = w16(m + 20);
        if ((w16(m) & 0x91) != 0x91 || mw > (uint32_t)w || mh > (uint32_t)h ||
            w8(m + 25) != 32 || w8(m + 27) != 6 || mw * mh <= area) continue;
        area = mw * mh; best = modes[i];
    }
    if (best < 0 || vbe(0x4F01, 0, best, 4608) != 0x4F) return -1;
    fb->addr = *(volatile uint32_t *)(m + 40); fb->pitch = w16(m + 16);
    fb->w = w16(m + 18); fb->h = w16(m + 20); fb->bpp = 32;
    fb->rpos = w8(m + 32); fb->rsize = w8(m + 31);
    fb->gpos = w8(m + 34); fb->gsize = w8(m + 33);
    fb->bpos = w8(m + 36); fb->bsize = w8(m + 35);
    return vbe(0x4F02, best | 0x4000, 0, 0) == 0x4F ? 0 : -1;
}
void hw_jump(uint32_t entry, uint32_t info, uint32_t magic) { kernel_jump(entry, info, magic); }
void hw_jump64(uint32_t entry, uint32_t info, uint32_t magic) { long_jump(entry, info, magic); }
void hw_jump16(void) { real_jump(); }
static void cpuid(uint32_t l, uint32_t *a, uint32_t *d) {
    uint32_t b, c;
    __asm__ volatile("cpuid" : "=a"(*a), "=b"(b), "=c"(c), "=d"(*d) : "a"(l), "c"(0));
}
int hw_has_long(void) {
    uint32_t a, d;
    cpuid(0x80000000, &a, &d);
    if (a < 0x80000001) return 0;
    cpuid(0x80000001, &a, &d);
    return d >> 29 & 1;
}
void hw_font(uint8_t out[4096]) {
    struct regs r = {0};
    r.eax = 0x1130; r.ebx = 0x0600;          /* 8x16 ROM font, ES:BP */
    bios_call(0x10, &r);
    phys_write((uint32_t)out, (void *)(((uint32_t)r.es << 4) + (r.flags >> 16)), 4096);
}
int hw_chainload(int n) {
    int disk = 0x80 + n + (usb ? 1 : 0);     /* when booted from USB, the USB stick is the first disk */
    uint8_t *dap = (uint8_t *)(BOUNCE + 2048);
    dap[0] = 16; dap[1] = 0;
    *(uint16_t *)(dap + 2) = 1;
    *(uint32_t *)(dap + 4) = 0x90000000u;    /* 9000:0000 */
    *(uint32_t *)(dap + 8) = 0;
    *(uint32_t *)(dap + 12) = 0;
    struct regs r = {0};
    r.eax = 0x4200; r.edx = disk; r.ds = BOUNCE >> 4; r.esi = 2048;
    bios_call(0x13, &r);
    if ((r.flags & 1) || *(volatile uint16_t *)0x901FE != 0xAA55) return -1;
    chain_jump(disk);
    return -1;
}

static int sector_io(int bios_drive, uint32_t lba, uint32_t ax) {
    uint8_t *dap = (uint8_t *)(BOUNCE + 2048);
    for (int t = 0; t < 3; t++) {
        /* rebuilt every try: a failing BIOS may overwrite the count */
        dap[0] = 16; dap[1] = 0;
        *(uint16_t *)(dap + 2) = 1;
        *(uint32_t *)(dap + 4) = BOUNCE >> 4 << 16;
        *(uint32_t *)(dap + 8) = lba;
        *(uint32_t *)(dap + 12) = 0;
        struct regs r = {0};
        r.eax = ax; r.edx = (uint32_t)bios_drive; r.ds = BOUNCE >> 4; r.esi = 2048;
        bios_call(0x13, &r);
        if (!(r.flags & 1)) return 0;
    }
    return -1;
}
int disk_read_sector(int bios_drive, uint32_t lba, void *buf) {
    if (sector_io(bios_drive, lba, 0x4200)) return -1;
    phys_write((uint32_t)buf, (void *)BOUNCE, 512);
    return 0;
}
int disk_write_sector(int bios_drive, uint32_t lba, const void *buf) {
    if (bios_drive == drive) return -1;          /* never overwrite the boot medium */
    phys_write(BOUNCE, buf, 512);
    return sector_io(bios_drive, lba, 0x4300);
}
int hw_bios_disk(int n) { return 0x80 + n + (usb ? 1 : 0); }
