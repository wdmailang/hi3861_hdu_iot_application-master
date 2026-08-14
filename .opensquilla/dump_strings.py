import struct, os, sys, zipfile

apk = r"D:\hi3861_hdu_iot_application-master\.opensquilla\attachments\6e07756f-611b-4447-968a-f3119b223a9a\4295e755f8a7-app-debug.apk"
z = zipfile.ZipFile(apk)
dexnames = [n for n in z.namelist() if n.endswith('.dex')]

def read_uleb(data, off):
    result = 0; shift = 0
    while True:
        b = data[off]; off += 1
        result |= (b & 0x7f) << shift
        if b & 0x80 == 0: break
        shift += 7
    return result, off

def decode_mutf8(data, off, end):
    units = []
    while off < end:
        b = data[off]
        if b == 0:
            off += 1; break
        if b < 0x80:
            units.append(b); off += 1
        elif (b & 0xE0) == 0xC0:
            val = ((b & 0x1F) << 6) | (data[off+1] & 0x3F)
            units.append(val); off += 2
        elif (b & 0xF0) == 0xE0:
            val = ((b & 0x0F) << 12) | ((data[off+1] & 0x3F) << 6) | (data[off+2] & 0x3F)
            units.append(val); off += 3
        else:
            off += 1
    raw = b''.join(struct.pack('>H', u) for u in units)
    return raw.decode('utf-16-be', errors='replace'), off

def get_strings(data):
    string_ids_size = struct.unpack_from('<I', data, 0x38)[0]
    string_ids_off = struct.unpack_from('<I', data, 0x3C)[0]
    strings = []
    for i in range(string_ids_size):
        off = struct.unpack_from('<I', data, string_ids_off + i*4)[0]
        u16size, p = read_uleb(data, off)
        s, _ = decode_mutf8(data, p, len(data))
        strings.append(s)
    return strings

out_lines = []
for n in dexnames:
    data = z.read(n)
    strings = get_strings(data)
    out_lines.append(f"##### {n} #####")
    out_lines.extend(strings)

outpath = r"D:\hi3861_hdu_iot_application-master\.opensquilla\all_strings.txt"
with open(outpath, 'w', encoding='utf-8') as f:
    f.write('\n'.join(out_lines))
print("wrote", outpath, "total lines", len(out_lines))
