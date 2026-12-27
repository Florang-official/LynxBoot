#include "boot.h"

void print(const char *s) { while (*s) con_putc(*s++); }
void print_num(uint32_t v) {
    char b[11]; int i = 10; b[i] = 0;
    do { b[--i] = '0' + v % 10; v /= 10; } while (v);
    print(b + i);
}
int str_len(const char *s) { int n = 0; while (s[n]) n++; return n; }
int str_eq(const char *a, const char *b) { while (*a && *a == *b) a++, b++; return *a == *b; }
void str_copy(char *d, const char *s, int cap) { while (cap > 1 && *s) *d++ = *s++, cap--; *d = 0; }
/* gcc may emit calls to these */
void *memcpy(void *d, const void *s, size_t n) { char *a = d; const char *b = s; while (n--) *a++ = *b++; return d; }
void *memset(void *d, int c, size_t n) { char *a = d; while (n--) *a++ = (char)c; return d; }

/* --- ISO9660 --- */
static uint8_t sec[2048];
static uint32_t cached = 0xFFFFFFFF;
static File root;
static uint32_t le32(const uint8_t *p) { return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24; }
static int load(uint32_t lba) {
    if (lba == cached) return 0;
    cached = 0xFFFFFFFF;
    if (disk_read(lba, sec)) return -1;
    cached = lba; return 0;
}
int fs_init(void) {
    if (load(16) || sec[0] != 1 || sec[1] != 'C' || sec[2] != 'D') return -1;
    root.lba = le32(sec + 158); root.size = le32(sec + 166); root.dir = 1;
    return 0;
}
int fs_list(const File *d, dir_cb cb, void *ctx) {
    if (d->vol) return fat_list(d, cb, ctx);
    for (uint32_t s = 0; s < (d->size + 2047) / 2048; s++) {
        uint32_t off = 0;
        while (off < 2048) {
            if (load(d->lba + s)) return -1;
            uint8_t *r = sec + off;
            int len = r[0], nl;
            if (!len) break;
            if (len < 34 || off + len > 2048) return -1;
            nl = r[32];
            off += len;
            if (33 + nl > len || (nl == 1 && r[33] < 2)) continue;
            char name[64]; int i = 0;
            for (; i < nl && i < 63 && r[33 + i] != ';'; i++) {
                char c = r[33 + i];
                name[i] = (c >= 'A' && c <= 'Z') ? c + 32 : c;
            }
            if (i && name[i - 1] == '.') i--;
            name[i] = 0;
            File f = { le32(r + 2), le32(r + 10), (r[25] & 2) != 0 };
            if (cb(name, &f, ctx)) return 1;
        }
    }
    return 0;
}
struct find { const char *name; File out; };
static int find_cb(const char *n, const File *f, void *c) {
    struct find *x = c;
    const char *a = x->name;
    for (; *n; n++, a++) {
        char k = (*a >= 'A' && *a <= 'Z') ? *a + 32 : *a;
        if (k != *n) return 0;
    }
    if (*a) return 0;
    x->out = *f; return 1;
}
int fs_find(const char *path, File *out) {
    File cur = root;
    if (path[0] == 'h' && path[1] == 'd' && path[2] >= '0' && path[2] <= '3' && path[3] == ':') {
        File r = { 0, 0, 1, path[2] - '0' + 1 };
        if (fat_mount(r.vol)) return -1;
        cur = r; path += 4;
    }
    while (*path) {
        if (*path == '/') { path++; continue; }
        char part[64]; int i = 0;
        while (*path && *path != '/') { if (i < 63) part[i++] = *path; path++; }
        part[i] = 0;
        struct find x = { part, {0, 0, 0} };
        if (!cur.dir || fs_list(&cur, find_cb, &x) != 1) return -1;
        cur = x.out;
    }
    *out = cur; return 0;
}
int fs_read(const File *f, uint32_t off, void *dst, uint32_t n) {
    uint8_t *d = dst;
    if (f->vol) return fat_read(f, off, dst, n);
    if (off > f->size || n > f->size - off) return -1;
    while (n) {
        uint32_t in = off % 2048, c = 2048 - in;
        if (c > n) c = n;
        if (load(f->lba + off / 2048)) return -1;
        memcpy(d, sec + in, c);
        d += c; off += c; n -= c;
    }
    return 0;
}

/* --- ELF + Multiboot 1/2 --- */
#define INFO 0x60000u               /* where boot info is placed */
struct seg { uint32_t off, addr, fsz, msz; };
static int hex(char c);
static uint8_t head[32768], chunk[2048], info[4096] __attribute__((aligned(8)));
static void put32(uint32_t o, uint32_t v) { memcpy(info + o, &v, 4); }

static int copy_file(const File *f, uint32_t off, uint32_t dst, uint32_t n) {
    for (uint32_t done = 0; done < n; ) {
        uint32_t c = n - done > sizeof chunk ? sizeof chunk : n - done;
        if (fs_read(f, off + done, chunk, c)) return -1;
        phys_write(dst + done, chunk, c);
        done += c;
    }
    return 0;
}
static void put_table(uint32_t at, uint32_t low) { uint32_t v[2] = { low, 0 }; phys_write(at, v, 8); }
static uint32_t tg;                 /* write position in multiboot2 info */
static uint32_t tag(uint32_t type, uint32_t size) {
    uint32_t o = tg;
    put32(o, type); put32(o + 4, size);
    tg += (size + 7) & ~7u;
    return o;
}
static void str_tag(uint32_t type, const char *s) {
    uint32_t o = tag(type, 9 + str_len(s));
    memcpy(info + o + 8, s, str_len(s) + 1);
}

static int g_gfx = -1, g_w, g_h, g_bits, g_textmenu;

/* 0 = OK or no .crc file */
static int crc_bad(const char *path, const File *f) {
    char name[104]; File c; char h[8];
    str_copy(name, path, 96);
    str_copy(name + str_len(name), ".crc", 5);
    if (fs_find(name, &c)) return 0;
    if (fs_read(&c, 0, h, 8)) return 1;
    uint32_t want = 0, crc = 0xFFFFFFFF;
    for (int i = 0; i < 8; i++) want = want << 4 | (hex(h[i]) & 15);
    for (uint32_t off = 0; off < f->size; ) {
        uint32_t n = f->size - off > sizeof chunk ? sizeof chunk : f->size - off;
        if (fs_read(f, off, chunk, n)) return 1;
        for (uint32_t i = 0; i < n; i++) {
            crc ^= chunk[i];
            for (int b = 0; b < 8; b++) crc = crc >> 1 ^ (0xEDB88320 & -(crc & 1));
        }
        off += n;
    }
    return ~crc != want;
}

const char *boot_kernel(const Entry *e) {
    File f;
    if (e->chain >= 0) {
        hw_chainload(e->chain);
        return "no OS on disk (cannot read a boot sector)";
    }
    if (fs_find(e->path, &f) || f.dir) return "OS not found (kernel file is missing)";
    if (crc_bad(e->path, &f)) return "OS is corrupted (checksum mismatch)";
    int bits = e->bits ? e->bits : g_bits ? g_bits : 32;
    if (bits == 16) {                   /* flat binary, no ELF */
        if (e->nmod || e->gfx == 1) return "bits=16 does not support modules or graphics";
        if (!f.size || f.size > 0x30000) return "a 16-bit kernel must be 1 B to 192 KB";
        uint8_t m[4] = {0};
        if (f.size >= 4 && !fs_read(&f, 0, m, 4) && le32(m) == 0x464C457F)
            return "bits=16 needs a flat binary, this is an ELF";
        if (copy_file(&f, 0, 0x20000, f.size)) return "disk read error";
        text_mode();
        hw_jump16();
        return "kernel returned";
    }
    if (f.size < 64) return "OS is corrupted (file too small)";
    uint32_t hl = f.size < sizeof head ? f.size : sizeof head;
    if (fs_read(&f, 0, head, hl)) return "disk read error";
    if (le32(head) != 0x464C457F) return "not an OS (file is not ELF)";
    int w = head[4] == 2;
    if ((head[4] != 1 && !w) || head[5] != 1) return "unsupported ELF";

    int mb = 0, want = 0, rw = 0, rh = 0;
    uint32_t entry = le32(head + 24), entry2 = 0;
    for (uint32_t i = 0; i + 16 <= hl && !mb; i += 8) {      /* multiboot2 takes priority */
        uint32_t len = le32(head + i + 8);
        if (le32(head + i) != 0xE85250D6 || le32(head + i + 4) != 0 || len < 24 || len > hl - i ||
            0xE85250D6u + len + le32(head + i + 12) != 0) continue;
        mb = 2;
        for (uint32_t t = i + 16; t + 8 <= i + len; ) {
            uint32_t type = head[t] | head[t + 1] << 8, opt = head[t + 2] & 1, sz = le32(head + t + 4);
            if (!type) break;
            if (sz < 8 || sz > i + len - t) return "bad multiboot2 tag";
            if (type == 1) {
                for (uint32_t q = t + 8; q + 4 <= t + sz; q += 4) {
                    uint32_t r = le32(head + q);
                    int have = (r >= 1 && r <= 4) || r == 6 || r == 8 || r == 14 || r == 15;
                    if (!have && !opt) return "kernel requires unsupported boot info";
                }
            } else if (type == 3 && sz >= 12) entry2 = le32(head + t + 8);
            else if (type == 5 && sz >= 20) { want = 1; rw = le32(head + t + 8); rh = le32(head + t + 12); }
            else if (type != 4 && type != 6 && !opt) return "kernel requires an unsupported multiboot2 tag";
            t += (sz + 7) & ~7u;
        }
    }
    for (uint32_t i = 0; i + 12 <= hl && i < 8192 && !mb; i += 4) {
        uint32_t fl = le32(head + i + 4);
        if (le32(head + i) != 0x1BADB002 || 0x1BADB002u + fl + le32(head + i + 8) != 0) continue;
        if (fl & 0xFFF8) return "multiboot requires an unsupported feature";
        mb = 1;
        if ((fl & 4) && i + 48 <= hl && !le32(head + i + 32)) { want = 1; rw = le32(head + i + 36); rh = le32(head + i + 40); }
    }
    if (bits == 64) {
        if (!w) return "bits=48/64 needs an ELF64 kernel";
        if (!hw_has_long()) return "this CPU is not 64-bit";
        if (!mb) mb = 1;
    }
    if (!mb) return "not an OS (no multiboot header)";
    if (entry2) entry = entry2;

    if (w && le32(head + 28)) return "entry point is above 4 GB";
    uint32_t phoff = le32(head + (w ? 32 : 28));
    uint32_t phsz = head[w ? 54 : 42], phn = head[w ? 56 : 44];
    if (phn > 16 || phsz < (w ? 56u : 32u)) return "OS is corrupted (invalid program headers)";

    struct seg s[16]; int ns = 0, ok = 0;
    uint32_t top = mem_top(), end = 0x100000;
    for (uint32_t i = 0; i < phn; i++) {
        uint8_t p[56];
        if (fs_read(&f, phoff + i * phsz, p, w ? 56 : 32)) return "OS is corrupted (unreadable program headers)";
        if (le32(p) != 1) continue;
        if (w && (le32(p + 12) || le32(p + 28) || le32(p + 36) || le32(p + 44)))
            return "segment is above 4 GB";
        struct seg g;
        g.off  = le32(p + (w ? 8 : 4));
        g.addr = le32(p + (w ? 24 : 12));
        g.fsz  = le32(p + (w ? 32 : 16));
        g.msz  = le32(p + (w ? 40 : 20));
        if (!g.msz) continue;
        if (g.off > f.size || g.fsz > f.size - g.off) return "OS is corrupted (file is truncated)";
        if (g.fsz > g.msz) return "bad segment size";
        if (g.addr < 0x100000 || g.addr >= top || g.msz > top - g.addr)
            return "segment outside memory (must be above 1 MB)";
        if (entry >= g.addr && entry - g.addr < g.msz) ok = 1;
        if (g.addr + g.msz > end) end = g.addr + g.msz;
        s[ns++] = g;
    }
    if (!ok) return "OS is corrupted (bad entry point)";

    /* modules: find and check first, write later */
    File mf[4]; uint32_t ms[4], me[4]; const char *margs[4];
    for (int i = 0; i < e->nmod; i++) {
        char path[96]; const char *p = e->mod[i]; int n = 0;
        while (*p && *p != ' ' && n < 95) path[n++] = *p++;
        path[n] = 0;
        while (*p == ' ') p++;
        margs[i] = p;
        if (fs_find(path, &mf[i]) || mf[i].dir) return "module not found";
        if (end > top - 4096) return "not enough memory for modules";
        ms[i] = (end + 4095) & ~4095u;
        if (mf[i].size > top - ms[i]) return "not enough memory for modules";
        end = me[i] = ms[i] + mf[i].size;
    }
    for (int i = 0; i < ns; i++) {
        if (copy_file(&f, s[i].off, s[i].addr, s[i].fsz)) return "disk read error";
        phys_zero(s[i].addr + s[i].fsz, s[i].msz - s[i].fsz);
    }
    for (int i = 0; i < e->nmod; i++)
        if (copy_file(&mf[i], 0, ms[i], mf[i].size)) return "module read error";

    static Mem map[32];
    int nm = hw_mmap(map, 32);
    int gfx = e->gfx != -2 ? e->gfx : g_gfx;
    if (gfx < 0) gfx = want;
    Fb fb = {0};
    if (gfx) {
        int x = e->w ? e->w : g_w ? g_w : rw ? rw : 1024;
        int y = e->w ? e->h : g_w ? g_h : rh ? rh : 768;
        if (vbe_set(x, y, &fb)) { text_mode(); return "graphics mode is not available"; }
    }
    uint32_t lowkb = mem_low_kb(), upkb = (top - 0x100000) / 1024;
    memset(info, 0, sizeof info);

    if (mb == 1) {
        put32(0, 1 | 4 | (e->nmod ? 8 : 0) | (nm ? 64 : 0) | 512 | (gfx ? 4096 : 0));
        put32(4, lowkb); put32(8, upkb);
        uint32_t str = 1024;
        str_copy((char *)info + str, e->args, 96); put32(16, INFO + str); str += 96;
        put32(20, e->nmod); put32(24, INFO + 128);
        for (int i = 0; i < e->nmod; i++) {
            put32(128 + i * 16, ms[i]); put32(132 + i * 16, me[i]); put32(136 + i * 16, INFO + str);
            str_copy((char *)info + str, margs[i], 96); str += 96;
        }
        for (int i = 0; i < nm; i++) { put32(256 + i * 24, 20); memcpy(info + 260 + i * 24, &map[i], 20); }
        put32(44, nm * 24); put32(48, INFO + 256);
        str_copy((char *)info + str, "LynxBoot", 16); put32(64, INFO + str);
        if (gfx) {
            put32(88, fb.addr); put32(96, fb.pitch); put32(100, fb.w); put32(104, fb.h);
            info[108] = fb.bpp; info[109] = 1;
            memcpy(info + 110, &fb.rpos, 6);
        }
    } else {
        tg = 8;
        str_tag(1, e->args);
        str_tag(2, "LynxBoot");
        for (int i = 0; i < e->nmod; i++) {
            uint32_t o = tag(3, 17 + str_len(margs[i]));
            put32(o + 8, ms[i]); put32(o + 12, me[i]);
            memcpy(info + o + 16, margs[i], str_len(margs[i]) + 1);
        }
        uint32_t o = tag(4, 16); put32(o + 8, lowkb); put32(o + 12, upkb);
        o = tag(6, 16 + nm * 24); put32(o + 8, 24);
        for (int i = 0; i < nm; i++) memcpy(info + o + 16 + i * 24, &map[i], 20);
        if (gfx) {
            o = tag(8, 38);
            put32(o + 8, fb.addr); put32(o + 16, fb.pitch); put32(o + 20, fb.w); put32(o + 24, fb.h);
            info[o + 28] = fb.bpp; info[o + 29] = 1;
            memcpy(info + o + 32, &fb.rpos, 6);
        }
        uint8_t r[36];
        if (hw_rsdp(r)) {
            int v2 = r[15] >= 2;
            o = tag(v2 ? 15 : 14, v2 ? 44 : 28);
            memcpy(info + o + 8, r, v2 ? 36 : 20);
        }
        tag(0, 8);
        put32(0, tg);
    }
    phys_write(INFO, info, sizeof info);
    uint32_t magic = mb == 1 ? 0x2BADB002 : 0x36D76289;
    if (bits == 64) {                   /* identity map 4 GB with 2 MB pages */
        phys_zero(0x70000, 0x6000);
        put_table(0x70000, 0x71003);
        for (int i = 0; i < 4; i++) put_table(0x71000 + i * 8, 0x72003 + i * 0x1000);
        for (uint32_t i = 0; i < 2048; i++) put_table(0x72000 + i * 8, i << 21 | 0x83);
        hw_jump64(entry, INFO, magic);
    } else hw_jump(entry, INFO, magic);
    return "kernel returned";
}

/* --- /boot/boot.cfg --- */
static Entry ent[8];
static int nent, timeout = 5, def = 1;
static char cfg[4096], title[64] = "LynxBoot", errmsg[40];

static int num(const char **p, int *out) {
    int v = 0, n = 0;
    while (**p >= '0' && **p <= '9' && n < 5) v = v * 10 + *(*p)++ - '0', n++;
    *out = v; return n;
}
static int parse_gfx(const char *v, int *g) {
    if (str_eq(v, "true")) *g = 1;
    else if (str_eq(v, "false")) *g = 0;
    else if (str_eq(v, "auto")) *g = -1;
    else return -1;
    return 0;
}
static int parse_res(const char *v, int *w, int *h) {
    int a, b;
    if (str_eq(v, "max")) { *w = *h = 65535; return 0; }
    if (!num(&v, &a) || *v++ != 'x' || !num(&v, &b) || *v || !a || !b) return -1;
    *w = a; *h = b; return 0;
}
static int parse_bits(const char *v, int *b) {
    if (str_eq(v, "16")) *b = 16;
    else if (str_eq(v, "32")) *b = 32;
    else if (str_eq(v, "48") || str_eq(v, "64")) *b = 64;   /* 48 = address width in 64-bit mode */
    else return -1;
    return 0;
}
static int hex(char c) { return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : -1; }
int cfg_set(const char *k, const char *v) {
    const char *p = v; int n;
    if (str_eq(k, "bits")) return parse_bits(v, &g_bits);
    if (str_eq(k, "menu")) {
        if (!str_eq(v, "text") && !str_eq(v, "graphics")) return -1;
        g_textmenu = str_eq(v, "text"); return 0;
    }
    if (str_eq(k, "graphics")) return parse_gfx(v, &g_gfx);
    if (str_eq(k, "resolution")) return parse_res(v, &g_w, &g_h);
    if (str_eq(k, "timeout")) { if (!num(&p, &n) || *p) return -1; timeout = n; return 0; }
    if (str_eq(k, "default")) { if (!num(&p, &n) || *p || !n) return -1; def = n; return 0; }
    if (str_eq(k, "title")) { str_copy(title, v, sizeof title); return 0; }
    if (str_eq(k, "color")) {
        if (hex(v[0]) < 0 || hex(v[1]) < 0 || v[2]) return -1;
        con_color(hex(v[0]) << 4 | hex(v[1])); return 0;
    }
    return -1;
}
static int entry_set(Entry *e, const char *k, const char *v) {
    if (str_eq(k, "kernel")) str_copy(e->path, v, sizeof e->path);
    else if (str_eq(k, "args")) str_copy(e->args, v, sizeof e->args);
    else if (str_eq(k, "module")) { if (e->nmod == 4) return -1; str_copy(e->mod[e->nmod++], v, 96); }
    else if (str_eq(k, "bits")) return parse_bits(v, &e->bits);
    else if (str_eq(k, "chainload")) {
        if (v[0] != 'h' || v[1] != 'd' || v[2] < '0' || v[2] > '3' || v[3]) return -1;
        e->chain = v[2] - '0';
    }
    else if (str_eq(k, "graphics")) return parse_gfx(v, &e->gfx);
    else if (str_eq(k, "resolution")) return parse_res(v, &e->w, &e->h);
    else return -1;
    return 0;
}
void cfg_manual(Entry *e, const char *path, const char *args) {
    memset(e, 0, sizeof *e); e->gfx = -2; e->chain = -1;
    str_copy(e->path, path, sizeof e->path); str_copy(e->args, args, sizeof e->args);
}
const char *cfg_load(void) {
    File f;
    nent = 0; timeout = 5; def = 1; g_gfx = -1; g_w = 0; g_h = 0; g_bits = 0; g_textmenu = 0; str_copy(title, "LynxBoot", sizeof title);
    if (fs_find("/boot/boot.cfg", &f)) return "missing /boot/boot.cfg";
    if (f.size >= sizeof cfg || fs_read(&f, 0, cfg, f.size)) return "cannot load boot.cfg (max 4 KB)";
    cfg[f.size] = 0;
    int line = 0, bad = 0;
    for (char *p = cfg; *p; ) {
        char *k = p; line++;
        while (*p && *p != '\n') { if (*p == '\r' || *p == '\t') *p = ' '; p++; }
        char *end = p;
        if (*p) p++;
        while (end > k && end[-1] == ' ') end--;
        *end = 0;
        while (*k == ' ') k++;
        if (!*k || *k == '#') continue;
        char *v = k;
        while (*v && *v != ' ' && *v != '=') v++;
        char sep = *v;
        if (sep) *v++ = 0;
        while (*v == ' ') v++;
        if (sep != '=' && *v == '=') v++;
        while (*v == ' ') v++;
        int r;
        if (str_eq(k, "entry")) {
            r = nent == 8 || !*v ? -1 : 0;
            if (!r) { cfg_manual(&ent[nent], "", ""); str_copy(ent[nent++].name, v, 32); }
        } else if (nent) r = entry_set(&ent[nent - 1], k, v);
        else r = cfg_set(k, v);
        if (r && !bad) bad = line;
    }
    if (bad) {
        str_copy(errmsg, "error in boot.cfg at line ", sizeof errmsg);
        char *d = errmsg + str_len(errmsg), t[8]; int i = 0;
        do t[i++] = '0' + bad % 10; while (bad /= 10);
        while (i) *d++ = t[--i];
        *d = 0;
        return errmsg;
    }
    if (!nent) return "no entries in boot.cfg";
    return 0;
}
void cfg_entries(void) {
    for (int i = 0; i < nent; i++) { print("  "); print_num(i + 1); print(") "); print(ent[i].name); print("\n"); }
}
const char *cfg_boot(int n) {
    if (n < 1 || n > nent) return "no such entry";
    return boot_kernel(&ent[n - 1]);
}
void kmain(int drive, int usb) {
    hw_init(drive, usb);
    con_clear();
    if (fs_init()) shell_run("cannot read the filesystem");
    const char *err = cfg_load();
    con_clear();
    print(title); print("\n");
    if (err) shell_run(err);
    if (!g_textmenu) {
        static const char *names[8];
        for (int i = 0; i < nent; i++) names[i] = ent[i].name;
        int sel = def >= 1 && def <= nent ? def - 1 : 0;
        int r = gui_menu(title, names, nent, sel, timeout);
        if (r != -2) {
            text_mode();
            if (r < 0) shell_run("requested by user");
            shell_run(cfg_boot(r + 1));
        }
        print(title); print("\n");
    }
    cfg_entries();
    print("Number = select, c = shell, Enter = default\n");
    int c = key_wait(timeout) ? key_get() & 0xFF : '\r';
    if (c == 'c') shell_run("requested by user");
    shell_run(cfg_boot(c >= '1' && c < '1' + nent ? c - '0' : def));
}
