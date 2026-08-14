import zipfile, re, os, sys

apk = r"D:\hi3861_hdu_iot_application-master\.opensquilla\attachments\6e07756f-611b-4447-968a-f3119b223a9a\4295e755f8a7-app-debug.apk"
outdir = r"D:\hi3861_hdu_iot_application-master\.opensquilla\apk_extract"
os.makedirs(outdir, exist_ok=True)

z = zipfile.ZipFile(apk)
names = z.namelist()
print("=== total entries:", len(names))

dex_files = [n for n in names if n.endswith('.dex')]
print("=== dex files:", dex_files)

# extract dex files
for n in dex_files:
    data = z.read(n)
    p = os.path.join(outdir, os.path.basename(n))
    with open(p, 'wb') as f:
        f.write(data)
    print("extracted", p, len(data))

# Also dump strings from all dex
def dump_strings(data, minlen=3):
    # find printable ascii runs
    out = []
    for m in re.finditer(rb'[\x20-\x7e]{%d,}' % minlen, data):
        s = m.group().decode('latin1')
        out.append(s)
    return out

all_strings = []
for n in dex_files:
    data = z.read(n)
    all_strings.extend(dump_strings(data))

print("\n=== total strings:", len(all_strings))

# search for keywords
keywords = ['left', 'right', 'forward', 'backward', 'back', 'stop', '7788', '192.168', 'send', 'udp', 'UDP', 'Datagram', 'Socket', 'http', 'forward', '前', '后', '左', '右', '转']
seen = set()
print("\n=== interesting strings ===")
for s in all_strings:
    low = s.lower()
    for kw in ['7788', '192.168', 'datagram', 'socket', 'forward', 'backward']:
        if kw in low:
            if s not in seen:
                seen.add(s)
                print(repr(s))
            break
