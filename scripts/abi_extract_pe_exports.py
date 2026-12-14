#!/usr/bin/env python3
import struct
import sys

path = sys.argv[1]
data = open(path, 'rb').read()
if data[:2] != b'MZ':
    raise SystemExit('not PE')
pe_off = struct.unpack_from('<I', data, 0x3C)[0]
if data[pe_off:pe_off + 4] != b'PE\x00\x00':
    raise SystemExit('bad PE sig')
coff = pe_off + 4
num_sections = struct.unpack_from('<H', data, coff + 2)[0]
opt_size = struct.unpack_from('<H', data, coff + 16)[0]
opt = coff + 20
magic = struct.unpack_from('<H', data, opt)[0]
if magic == 0x10b:
    dd_off = opt + 96
elif magic == 0x20b:
    dd_off = opt + 112
else:
    raise SystemExit('unknown PE magic')
export_rva, _export_size = struct.unpack_from('<II', data, dd_off)
if export_rva == 0:
    raise SystemExit('no export dir')
sects = []
for i in range(num_sections):
    sh = opt + opt_size + i * 40
    vsize, vaddr, _rsize, rptr = struct.unpack_from('<IIII', data, sh + 8)
    sects.append((vaddr, vsize, rptr, _rsize))


def rva_to_off(rva):
    for va, vs, rp, rs in sects:
        size = max(vs, rs)
        if va <= rva < va + size:
            return rp + (rva - va)
    return None


exp_off = rva_to_off(export_rva)
names_off = rva_to_off(struct.unpack_from('<I', data, exp_off + 32)[0])
num_names = struct.unpack_from('<I', data, exp_off + 24)[0]
for i in range(num_names):
    name_ptr_rva = struct.unpack_from('<I', data, names_off + i * 4)[0]
    name_off = rva_to_off(name_ptr_rva)
    if name_off is None:
        continue
    end = data.find(b'\x00', name_off)
    name = data[name_off:end].decode('utf-8', 'replace')
    if name.startswith('logcore_'):
        sys.stdout.buffer.write((name + '\n').encode('utf-8'))
