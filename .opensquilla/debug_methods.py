import struct, zipfile

apk = r"D:\hi3861_hdu_iot_application-master\.opensquilla\attachments\6e07756f-611b-4447-968a-f3119b223a9a\4295e755f8a7-app-debug.apk"
z = zipfile.ZipFile(apk)

def read_uleb(data, off):
    r=0; s=0
    while True:
        b=data[off]; off+=1
        r |= (b&0x7f)<<s
        if not (b&0x80): break
        s+=7
    return r, off

def decode_mutf8(data, off, end):
    units=[]
    while off<end:
        b=data[off]
        if b==0: off+=1; break
        if b<0x80: units.append(b); off+=1
        elif (b&0xE0)==0xC0:
            units.append(((b&0x1F)<<6)|(data[off+1]&0x3F)); off+=2
        elif (b&0xF0)==0xE0:
            units.append(((b&0x0F)<<12)|((data[off+1]&0x3F)<<6)|(data[off+2]&0x3F)); off+=3
        else: off+=1
    return b''.join(struct.pack('>H',u) for u in units).decode('utf-16-be','replace'), off

for dn in ['classes3.dex','classes.dex','classes2.dex','classes4.dex','classes5.dex']:
    data=z.read(dn)
    ssz=struct.unpack_from('<I',data,0x38)[0]; soff=struct.unpack_from('<I',data,0x3C)[0]
    tsz=struct.unpack_from('<I',data,0x40)[0]; toff=struct.unpack_from('<I',data,0x44)[0]
    msz=struct.unpack_from('<I',data,0x58)[0]; moff=struct.unpack_from('<I',data,0x5C)[0]
    strings=[]
    for i in range(ssz):
        o=struct.unpack_from('<I',data,soff+i*4)[0]
        _,p=read_uleb(data,o)
        s,_=decode_mutf8(data,p,len(data))
        strings.append(s)
    types=[struct.unpack_from('<I',data,toff+i*4)[0] for i in range(tsz)]
    # find MainActivity type idx
    main_t=None
    for ti,t in enumerate(types):
        if strings[t]=='Lcom/example/remotecontrol/MainActivity;':
            main_t=ti
    if main_t is None: continue
    print(f"===== {dn}: MainActivity type_idx={main_t}, method_ids={msz} =====")
    # print method_ids for MainActivity class
    for mi in range(msz):
        base=moff+mi*8
        cls=struct.unpack_from('<H',data,base)[0]
        name=struct.unpack_from('<I',data,base+4)[0]
        if cls==main_t:
            print(f"  method_ids[{mi}] = {strings[name]}")
