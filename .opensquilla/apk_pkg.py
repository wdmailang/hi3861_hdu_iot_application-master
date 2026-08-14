import zipfile, re, os

apk = r"D:\hi3861_hdu_iot_application-master\.opensquilla\attachments\6e07756f-611b-4447-968a-f3119b223a9a\4295e755f8a7-app-debug.apk"
z = zipfile.ZipFile(apk)

# 1. find package name from binary AndroidManifest via raw bytes search
data = z.read('AndroidManifest.xml')
# package names often appear as plain ascii in binary manifest
pkg = re.findall(rb'[a-z][a-z0-9_]*(\.[a-z][a-z0-9_]*)+', data)
print("=== candidate package strings in manifest ===")
from collections import Counter
c = Counter(p.decode() for p in pkg)
for k,v in c.most_common(40):
    print(k, v)
