"""Write a small FAT16 or FAT32 image with /boot/<long name> for the tests."""
import struct, sys
out, fat32 = sys.argv[1], sys.argv[2] == '32'
clusters = 66000 if fat32 else 5000
esize = 4 if fat32 else 2
reserved = 32 if fat32 else 1
fatsz = ((clusters + 2) * esize + 511) // 512
rootsecs = 0 if fat32 else 32
data = reserved + fatsz + rootsecs
total = data + clusters
img = bytearray(total * 512)
b = img
struct.pack_into('<HBHBH', b, 11, 512, 1, reserved, 1, 0 if fat32 else 512)
struct.pack_into('<I', b, 32, total)
if fat32:
    struct.pack_into('<I', b, 36, fatsz); struct.pack_into('<I', b, 44, 2)
else:
    struct.pack_into('<H', b, 22, fatsz)
b[510:512] = b'\x55\xaa'
def setfat(c, v): struct.pack_into('<I' if fat32 else '<H', img, reserved * 512 + c * esize, v)
end = 0x0FFFFFFF if fat32 else 0xFFFF
def clus(c): return (data + c - 2) * 512
def entry(at, short, attr, cl, size):
    img[at:at+11] = short; img[at+11] = attr
    struct.pack_into('<H', img, at + 20, cl >> 16)
    struct.pack_into('<HI', img, at + 26, cl & 0xFFFF, size)
root = clus(2) if fat32 else (reserved + fatsz) * 512
if fat32: setfat(2, end)
entry(root, b'BOOT       ', 0x10, 3, 0); setfat(3, end)
name = 'long-file-name.txt'
u = [ord(c) for c in name] + [0]
u += [0xFFFF] * (26 - len(u))
at = clus(3)
for seq in (2, 1):
    part = u[(seq - 1) * 13: seq * 13]
    e = bytearray(32); e[0] = seq | (0x40 if seq == 2 else 0); e[11] = 0x0F
    for off, ch in zip((1,3,5,7,9,14,16,18,20,22,24,28,30), part):
        struct.pack_into('<H', e, off, ch)
    img[at:at+32] = e; at += 32
body = (b'x' * 1100) + b'\nFAT-OK\n'
entry(at, b'LONG-F~1TXT', 0x20, 4, len(body))
for i, c in enumerate((4, 7, 5)):          # fragmented on purpose
    img[clus(c):clus(c)+len(body[i*512:(i+1)*512])] = body[i*512:(i+1)*512]
setfat(4, 7); setfat(7, 5); setfat(5, end)
open(out, 'wb').write(img)
