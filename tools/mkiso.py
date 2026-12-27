#!/usr/bin/env python3
"""mkiso.py loader.bin mbr.bin directory output.iso  (El Torito, BIOS)"""
import os, sys, struct
S = 2048
loader, mbr, src, out = sys.argv[1:5]
both32 = lambda v: struct.pack('<I', v) + struct.pack('>I', v)
both16 = lambda v: struct.pack('<H', v) + struct.pack('>H', v)
pad = lambda b: b + bytes(-len(b) % S)

def scan(path, parent=None, name=''):
    n = dict(name=name, parent=parent, dir=os.path.isdir(path), path=path, kids=[])
    if n['dir']:
        for e in sorted(os.listdir(path), key=str.upper):
            n['kids'].append(scan(os.path.join(path, e), n, e.upper()))
    return n

root = scan(src)
# add a .crc next to each kernel so the loader can detect corruption
import zlib
for d in root['kids']:
    if d['dir'] and d['name'] == 'BOOT':
        for k in list(d['kids']):
            if k['name'].endswith(('.ELF', '.BIN')):
                crc = zlib.crc32(open(k['path'], 'rb').read())
                d['kids'].append(dict(name=k['name'] + '.CRC', parent=d, dir=False, path=None, kids=[], raw=b'%08x' % crc))
        d['kids'].sort(key=lambda k: k['name'])
dirs = [root]
for d in dirs:
    dirs += [k for k in d['kids'] if k['dir']]

def rec(name, lba, size, isdir):
    r = bytearray([0, 0]) + both32(lba) + both32(size) + bytes(7)
    r += bytes([2 if isdir else 0, 0, 0]) + both16(1) + bytes([len(name)]) + name
    if len(r) % 2: r += b'\0'
    r[0] = len(r)
    return bytes(r)

# 16 PVD, 17 boot record, 18 terminator, 19 L-tab, 20 M-tab, 21 boot catalog
lba = 22
for d in dirs:
    d['lba'], d['size'] = lba, S      # jeden sektor na adresar
    lba += 1
boot = open(loader, 'rb').read()
boot_lba = lba
lba += len(pad(boot)) // S
files = [k for d in dirs for k in d['kids'] if not k['dir']]
for f in files:
    f['data'] = f['raw'] if f['path'] is None else open(f['path'], 'rb').read()
    f['lba'], f['size'] = lba, len(f['data'])
    lba += len(pad(f['data'])) // S

def table(e):
    t = b''
    for d in dirs:
        nm = d['name'].encode() or b'\0'
        par = dirs.index(d['parent']) + 1 if d['parent'] else 1
        t += struct.pack(e + 'BBIH', len(nm), 0, d['lba'], par) + nm + bytes(len(nm) % 2)
    return t

img = bytearray(lba * S)
def put(n, b): img[n*S:n*S+len(b)] = b
pvd = bytearray(S)
pvd[0:7] = b'\x01CD001\x01'
pvd[8:72] = b' ' * 64
pvd[40:48] = b'LYNXBOOT'
pvd[80:88] = both32(lba)
pvd[120:124] = both16(1); pvd[124:128] = both16(1); pvd[128:132] = both16(S)
pvd[132:140] = both32(len(table('<')))
pvd[140:144] = struct.pack('<I', 19); pvd[148:152] = struct.pack('>I', 20)
pvd[156:190] = rec(b'\0', root['lba'], S, True)
pvd[881] = 1
put(16, pvd)
br = bytearray(S)
br[0:7] = b'\x00CD001\x01'; br[7:30] = b'EL TORITO SPECIFICATION'
br[71:75] = struct.pack('<I', 21)
put(17, br)
put(18, b'\xffCD001\x01')
put(19, table('<')); put(20, table('>'))
val = bytearray(32); val[0] = 1; val[30:32] = b'\x55\xaa'
val[28:30] = struct.pack('<H', -sum(struct.unpack('<16H', val)) & 0xFFFF)
count = (len(boot) + 511) // 512
put(21, bytes(val) + struct.pack('<BBHBBHI', 0x88, 0, 0, 0, 0, count, boot_lba) + bytes(20))
for d in dirs:
    par = d['parent'] or d
    data = rec(b'\0', d['lba'], S, True) + rec(b'\1', par['lba'], S, True)
    for k in d['kids']:
        nm = k['name'] if k['dir'] else k['name'] + ('' if '.' in k['name'] else '.') + ';1'
        data += rec(nm.encode(), k['lba'], k['size'], k['dir'])
    assert len(data) <= S, 'moc souboru v adresari'
    put(d['lba'], data)
put(boot_lba, boot)
for f in files: put(f['lba'], f['data'])
# hybrid: MBR v system area, so the ISO can be written to USB
m = bytearray(open(mbr, 'rb').read().ljust(440, b'\0'))
assert len(m) == 440
m[0x1A8:0x1AC] = struct.pack('<I', boot_lba * 4)
m[0x1B0:0x1B2] = struct.pack('<H', count)
img[0:440] = m
img[446:462] = struct.pack('<B3sB3sII', 0x80, b'\x00\x02\x00', 0x17, b'\xfe\xff\xff', 1, lba * 4 - 1)
img[510:512] = b'\x55\xaa'
open(out, 'wb').write(img)
print(out, len(img), 'B, loader', len(boot), 'B')
