#pragma once
#include <stdint.h>
#include <stddef.h>
#ifdef __cplusplus
extern "C" {
#endif
typedef struct { uint32_t base_lo, base_hi, len_lo, len_hi, type; } Mem;
typedef struct { uint32_t addr, pitch, w, h; uint8_t bpp, rpos, rsize, gpos, gsize, bpos, bsize; } Fb;
typedef struct {
    char name[32], path[96], args[96], mod[4][96];
    int nmod, gfx, w, h, bits, chain;          /* gfx: -1 auto, -2 inherit; w 0 = inherit */
} Entry;
/* hardware (hw.c, test/host.c in tests) */
void hw_init(int drive, int usb);
void con_putc(char c);
void con_clear(void);
void con_color(int attr);
int  key_get(void);
int  key_wait(int seconds);
int  disk_read(uint32_t lba, void *buf2048);
/* 512-byte sectors of a BIOS hard disk (0x80...), not for CD-ROM */
int  disk_read_sector(int bios_drive, uint32_t lba, void *buf);
int  disk_write_sector(int bios_drive, uint32_t lba, const void *buf);
int  hw_bios_disk(int n);            /* hdN -> BIOS drive number */
void phys_write(uint32_t dst, const void *src, uint32_t n);
void phys_zero(uint32_t dst, uint32_t n);
uint32_t mem_top(void);
uint32_t mem_low_kb(void);
int  hw_mmap(Mem *m, int max);
int  hw_rsdp(uint8_t out[36]);
int  vbe_set(int w, int h, Fb *fb);   /* 0 = ok */
void text_mode(void);
int  hw_has_long(void);
void hw_jump64(uint32_t entry, uint32_t info, uint32_t magic);
void hw_jump16(void);
void hw_font(uint8_t out[4096]);
int  hw_chainload(int disk);   /* returns only on failure */
int  gui_menu(const char *title, const char *const *names, int n, int sel, int timeout);
void hw_reboot(void);
void hw_halt(void);
void hw_jump(uint32_t entry, uint32_t info, uint32_t magic);
/* core.c */
void print(const char *s);
void print_num(uint32_t v);
int  str_len(const char *s);
int  str_eq(const char *a, const char *b);
void str_copy(char *d, const char *s, int cap);
typedef struct { uint32_t lba, size; int dir, vol; } File;   /* vol 0 = boot ISO, 1-4 = hd0-hd3 */
typedef int (*dir_cb)(const char *name, const File *f, void *ctx);
int  fs_init(void);
int  fat_mount(int vol);
int  fat_list(const File *dir, dir_cb cb, void *ctx);
int  fat_read(const File *f, uint32_t off, void *dst, uint32_t n);
int  fs_list(const File *dir, dir_cb cb, void *ctx);
int  fs_find(const char *abs_path, File *out);
int  fs_read(const File *f, uint32_t off, void *dst, uint32_t n);
const char *boot_kernel(const Entry *e);   /* returns an error message */
const char *cfg_load(void);
int  cfg_set(const char *key, const char *val);  /* global option, 0 = ok */
void cfg_entries(void);
const char *cfg_boot(int n);
void cfg_manual(Entry *e, const char *path, const char *args);
/* shell.cpp */
void shell_run(const char *reason);
#ifdef __cplusplus
}
#endif
