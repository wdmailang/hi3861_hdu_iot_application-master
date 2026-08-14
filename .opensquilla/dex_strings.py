import struct, os, sys, zipfile

apk = r"D:\hi3861_hdu_iot_application-master\.opensquilla\attachments\6e07756f-611b-4447-968a-f3119b223a9a\4295e755f8a7-app-debug.apk"
z = zipfile.ZipFile(apk)
dexnames = [n for n in z.namelist() if n.endswith('.dex')]

def read_uleb(data, off):
    result = 0
    shift = 0
    while True:
        b = data[off]
        off += 1
        result |= (b & 0x7f) << shift
        if b & 0x80 == 0:
            break
        shift += 7
    return result, off

def decode_mutf8(data, off, end):
    # decode MUTF-8 bytes until 0x00 terminator, producing UTF-16 code units
    units = []
    while off < end:
        b = data[off]
        if b == 0:
            off += 1
            break
        if b < 0x80:
            units.append(b)
            off += 1
        elif (b & 0xE0) == 0xC0:
            b2 = data[off+1]
            val = ((b & 0x1F) << 6) | (b2 & 0x3F)  # MUTF-8 null = 0xC0 0x80 -> 0
            units.append(val)
            off += 2
        elif (b & 0xF0) == 0xE0:
            b2 = data[off+1]; b3 = data[off+2]
            val = ((b & 0x0F) << 12) | ((b2 & 0x3F) << 6) | (b3 & 0x3F)
            units.append(val)
            off += 3
        else:
            off += 1
    raw = b''.join(struct.pack('>H', u) for u in units)
    return raw.decode('utf-16-be', errors='replace'), off

def parse_dex(data):
    string_ids_size = struct.unpack_from('<I', data, 0x38)[0]
    string_ids_off = struct.unpack_from('<I', data, 0x3C)[0]
    type_ids_size = struct.unpack_from('<I', data, 0x40)[0]
    type_ids_off = struct.unpack_from('<I', data, 0x44)[0]
    class_defs_size = struct.unpack_from('<I', data, 0x60)[0]
    class_defs_off = struct.unpack_from('<I', data, 0x64)[0]

    strings = []
    for i in range(string_ids_size):
        off = struct.unpack_from('<I', data, string_ids_off + i*4)[0]
        # read uleb utf16 size
        u16size, p = read_uleb(data, off)
        s, _ = decode_mutf8(data, p, len(data))
        strings.append(s)

    # type_ids -> descriptor string index
    type_desc = []
    for i in range(type_ids_size):
        idx = struct.unpack_from('<I', data, type_ids_off + i*4)[0]
        type_desc.append(idx)

    classes = []
    for i in range(class_defs_size):
        base = class_defs_off + i*32
        class_idx = struct.unpack_from('<I', data, base)[0]
        access = struct.unpack_from('<I', data, base+4)[0]
        superclass_idx = struct.unpack_from('<I', data, base+8)[0]
        source_file_idx = struct.unpack_from('<I', data, base+16)[0]
        desc = strings[type_desc[class_idx]]
        classes.append((desc, access, source_file_idx))

    return strings, classes

all_strings = set()
all_classes = []
for n in dexnames:
    data = z.read(n)
    strings, classes = parse_dex(data)
    all_strings.update(strings)
    all_classes.extend(classes)

# classes in the app package
print("=== com.example.remotecontrol classes ===")
app_classes = [c for c in all_classes if c[0].startswith('Lcom/example/remotecontrol')]
for c in app_classes:
    print(c)

print("\n=== ALL app package-related strings (short, command-like) ===")
# sort strings, filter short ones that look like commands
candidates = sorted(all_strings)
keywords = ['left','right','forward','backward','back','stop','up','down','192.168','7788','turn','motor','wheel','speed','加速','后退','前进','左','右','停','转']
for s in candidates:
    ls = s.lower()
    if any(k in ls for k in ['192.168','7788','left','right','forward','backward','turn','motor','stop']) and len(s) <= 40:
        print(repr(s))
