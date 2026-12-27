/* read-only FAT16/FAT32 with long file names; File.vol = 1 + disk index */
#include "boot.h"
static struct {
    int vol, fat32;
    uint32_t fat, root, data, spc, rootsecs, rootclus, clusters;
} v;
static uint8_t sec[512], tab[512];
static uint32_t tab_lba;

static uint32_t le16(const uint8_t *p) { return p[0] | p[1] << 8; }
static uint32_t le32(const uint8_t *p) { return le16(p) | le16(p + 2) << 16; }
static int rd(uint32_t lba, uint8_t *b) { return disk_read_sector(hw_bios_disk(v.vol - 1), lba, b); }
static int is_bpb(void) {
    return le16(sec + 11) == 512 && sec[13] && !(sec[13] & (sec[13] - 1)) && le16(sec + 14) && sec[16] && sec[16] <= 2;
}
int fat_mount(int vol) {
    if (v.vol == vol) return 0;
    v.vol = vol; tab_lba = 0;
    uint32_t start = 0;
    if (rd(0, sec) || le16(sec + 510) != 0xAA55) goto fail;
    if (!is_bpb()) {                          /* MBR: first FAT partition */
        for (int i = 0; i < 4 && !start; i++) {
            const uint8_t *p = sec + 446 + 16 * i;
            if (p[4] == 4 || p[4] == 6 || p[4] == 11 || p[4] == 12 || p[4] == 14) start = le32(p + 8);
        }
        if (!start || rd(start, sec) || le16(sec + 510) != 0xAA55 || !is_bpb()) goto fail;
    }
    uint32_t fatsz = le16(sec + 22) ? le16(sec + 22) : le32(sec + 36);
    uint32_t total = le16(sec + 19) ? le16(sec + 19) : le32(sec + 32);
    v.spc = sec[13];
    v.fat = start + le16(sec + 14);
    v.root = v.fat + sec[16] * fatsz;
    v.rootsecs = (le16(sec + 17) * 32 + 511) / 512;
    v.data = v.root + v.rootsecs;
    uint32_t meta = v.data - start;
    if (!fatsz || total <= meta) goto fail;
    v.clusters = (total - meta) / v.spc;
    if (v.clusters < 4085) goto fail;         /* FAT12 */
    v.fat32 = v.clusters >= 65525;
    v.rootclus = v.fat32 ? le32(sec + 44) : 0;
    return 0;
fail:
    v.vol = 0;
    return -1;
}
/* next cluster, or 0 at the end of the chain or on error */
static uint32_t next(uint32_t c) {
    uint32_t off = c * (v.fat32 ? 4 : 2), lba = v.fat + off / 512;
    if (lba != tab_lba) { if (rd(lba, tab)) { tab_lba = 0; return 0; } tab_lba = lba; }
    uint32_t n = v.fat32 ? le32(tab + off % 512) & 0x0FFFFFFF : le16(tab + off % 512);
    return n >= 2 && n < v.clusters + 2 ? n : 0;
}
static uint32_t clus_lba(uint32_t c) { return v.data + (c - 2) * v.spc; }

int fat_list(const File *d, dir_cb cb, void *ctx) {
    if (fat_mount(d->vol)) return -1;
    char name[64];
    int lfn = 0;
    uint32_t c = d->lba ? d->lba : v.rootclus, hops = 0;
    for (uint32_t i = 0; ; i++) {
        uint32_t lba;
        if (!c) {                             /* FAT16 fixed root */
            if (i >= v.rootsecs) return 0;
            lba = v.root + i;
        } else {
            if (i && i % v.spc == 0) { c = next(c); if (!c || ++hops > v.clusters) return 0; }
            if (c < 2 || c >= v.clusters + 2) return -1;
            lba = clus_lba(c) + i % v.spc;
        }
        for (int e = 0; e < 512; e += 32) {
            if (rd(lba, sec)) return -1;      /* again: the callback may read */
            uint8_t *p = sec + e;
            if (!p[0]) return 0;
            if (p[0] == 0xE5) { lfn = 0; continue; }
            if ((p[11] & 0x3F) == 0x0F) {
                static const uint8_t at[13] = { 1, 3, 5, 7, 9, 14, 16, 18, 20, 22, 24, 28, 30 };
                int seq = (p[0] & 0x1F) - 1;
                if (p[0] & 0x40) { for (int k = 0; k < 64; k++) name[k] = 0; lfn = 1; }
                for (int k = 0; k < 13; k++) {
                    int pos = seq * 13 + k;
                    uint32_t ch = le16(p + at[k]);
                    if (seq >= 0 && pos < 63 && ch != 0xFFFF) name[pos] = ch < 128 ? ch : '?';
                }
                continue;
            }
            if (p[11] & 0x08 || p[0] == '.') { lfn = 0; continue; }
            if (!lfn) {                       /* plain 8.3 name */
                int n = 0;
                for (int k = 0; k < 8 && p[k] != ' '; k++) name[n++] = p[k];
                if (p[8] != ' ') name[n++] = '.';
                for (int k = 8; k < 11 && p[k] != ' '; k++) name[n++] = p[k];
                name[n] = 0;
            }
            lfn = 0;
            for (int k = 0; name[k]; k++) if (name[k] >= 'A' && name[k] <= 'Z') name[k] += 32;
            File f = { le16(p + 26) | (v.fat32 ? le16(p + 20) << 16 : 0), le32(p + 28), (p[11] & 0x10) != 0, d->vol };
            if (cb(name, &f, ctx)) return 1;
        }
    }
}
int fat_read(const File *f, uint32_t off, void *dst, uint32_t n) {
    static uint32_t cvol, cfirst, cidx, ccur;   /* cache of the last position */
    static uint8_t buf[512];
    uint8_t *d = dst;
    if (off > f->size || n > f->size - off || fat_mount(f->vol)) return -1;
    while (n) {
        uint32_t want = off / (v.spc * 512);
        if (cvol != (uint32_t)f->vol || cfirst != f->lba || want < cidx) cvol = f->vol, cfirst = ccur = f->lba, cidx = 0;
        while (cidx < want && ccur) ccur = next(ccur), cidx++;
        if (ccur < 2 || ccur >= v.clusters + 2) { cvol = 0; return -1; }
        uint32_t in = off % 512, c = 512 - in;
        if (c > n) c = n;
        if (rd(clus_lba(ccur) + off / 512 % v.spc, buf)) return -1;
        for (uint32_t i = 0; i < c; i++) d[i] = buf[in + i];
        d += c; off += c; n -= c;
    }
    return 0;
}
