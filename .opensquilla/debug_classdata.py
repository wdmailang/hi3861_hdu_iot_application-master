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

data=z.read('classes3.dex')
ssz=struct.unpack_from('<I',data,0x38)[0]; soff=struct.unpack_from('<I',data,0x3C)[0]
tsz=struct.unpack_from('<I',data,0x40)[0]; toff=struct.unpack_from('<I',data,0x44)[0]
fsz=struct.unpack_from('<I',data,0x50)[0]; foff=struct.unpack_from('<I',data,0x54)[0]
csz=struct.unpack_from('<I',data,0x60)[0]; coff=struct.unpack_from('<I',data,0x64)[0]
strings=[]
for i in range(ssz):
    o=struct.unpack_from('<I',data,soff+i*4)[0]
    _,p=read_uleb(data,o)
    s,_=decode_mutf8(data,p,len(data))
    strings.append(s)
types=[struct.unpack_from('<I',data,toff+i*4)[0] for i in range(tsz)]
fields=[]
for i in range(fsz):
    base=foff+i*8
    fields.append((struct.unpack_from('<H',data,base)[0], struct.unpack_from('<I',data,base+4)[0]))

main_t=None
for ti,t in enumerate(types):
    if strings[t]=='Lcom/example/remotecontrol/MainActivity;': main_t=ti

for ci in range(csz):
    base=coff+ci*32
    cls=struct.unpack_from('<I',data,base)[0]
    cdata=struct.unpack_from('<I',data,base+24)[0]
    if cls==main_t:
        print("MainActivity class_idx", main_t, "class_data_off", cdata)
        off=cdata
        sfs,off=read_uleb(data,off)
        ifs,off=read_uleb(data,off)
        dms,off=read_uleb(data,off)
        vms,off=read_uleb(data,off)
        print(f"sfs={sfs} ifs={ifs} dms={dms} vms={vms}")
        # fields
        fidx=0
        for i in range(sfs+ifs):
            d,off=read_uleb(data,off); a,off=read_uleb(data,off)
            fidx+=d
            nm = strings[fields[fidx][1]] if fidx < len(fields) else '??'
            print(f"  field diff={d} (idx {fidx}) acc={a:#x} name={nm}")
        # methods
        msz2=struct.unpack_from('<I',data,0x58)[0]; moff2=struct.unpack_from('<I',data,0x5C)[0]
        midx=0
        for i in range(dms+vms):
            d,off=read_uleb(data,off); a,off=read_uleb(data,off); c,off=read_uleb(data,off)
            midx+=d
            # resolve method name
            base=moff2+midx*8
            nmidx=struct.unpack_from('<I',data,base+4)[0]
            print(f"  method diff={d} (idx {midx}) acc={a:#x} code={c} name={strings[nmidx]}")
