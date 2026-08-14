import struct, zipfile

apk = r"D:\hi3861_hdu_iot_application-master\.opensquilla\attachments\6e07756f-611b-4447-968a-f3119b223a9a\4295e755f8a7-app-debug.apk"
z = zipfile.ZipFile(apk)

FMT = {
0x00:1,0x01:1,0x02:2,0x03:3,0x04:1,0x05:2,0x06:3,0x07:1,0x08:2,0x09:3,
0x0A:1,0x0B:1,0x0C:1,0x0D:1,0x0E:1,0x0F:1,0x10:1,0x11:1,0x12:1,0x13:2,
0x14:3,0x15:2,0x16:2,0x17:3,0x18:5,0x19:2,0x1A:2,0x1B:3,0x1C:2,0x1D:1,
0x1E:1,0x1F:2,0x20:2,0x21:1,0x22:2,0x23:2,0x24:3,0x25:3,0x26:3,0x27:1,
0x28:1,0x29:2,0x2A:3,0x2B:3,0x2C:3,0x2D:2,0x2E:2,0x2F:2,0x30:2,0x31:2,
0x32:2,0x33:2,0x34:2,0x35:2,0x36:2,0x37:2,0x38:2,0x39:2,0x3A:2,0x3B:2,
0x3C:2,0x3D:2,0x44:2,0x45:2,0x46:2,0x47:2,0x48:2,0x49:2,0x4A:2,0x4B:2,
0x4C:2,0x4D:2,0x4E:2,0x4F:2,0x50:2,0x51:2,0x52:2,0x53:2,0x54:2,0x55:2,
0x56:2,0x57:2,0x58:2,0x59:2,0x5A:2,0x5B:2,0x5C:2,0x5D:2,0x5E:2,0x5F:2,
0x60:2,0x61:2,0x62:2,0x63:2,0x64:2,0x65:2,0x66:2,0x67:2,0x68:2,0x69:2,
0x6A:2,0x6B:2,0x6C:2,0x6D:2,0x6E:3,0x6F:3,0x70:3,0x71:3,0x72:3,0x74:3,
0x75:3,0x76:3,0x77:3,0x78:3,0x7B:1,0x7C:1,0x7D:1,0x7E:1,0x7F:1,0x80:1,
0x81:1,0x82:1,0x83:1,0x84:1,0x85:1,0x86:1,0x87:1,0x88:1,0x89:1,0x8A:1,
0x8B:1,0x8C:1,0x8D:1,0x8E:1,0x8F:1,0x90:2,0x91:2,0x92:2,0x93:2,0x94:2,
0x95:2,0x96:2,0x97:2,0x98:2,0x99:2,0x9A:2,0x9B:2,0x9C:2,0x9D:2,0x9E:2,
0x9F:2,0xA0:2,0xA1:2,0xA2:2,0xA3:2,0xA4:2,0xA5:2,0xA6:2,0xA7:2,0xA8:2,
0xA9:2,0xAA:2,0xAB:2,0xAC:2,0xAD:2,0xAE:2,0xAF:2,0xB0:1,0xB1:1,0xB2:1,
0xB3:1,0xB4:1,0xB5:1,0xB6:1,0xB7:1,0xB8:1,0xB9:1,0xBA:1,0xBB:1,0xBC:1,
0xBD:1,0xBE:1,0xBF:1,0xC0:1,0xC1:1,0xC2:1,0xC3:1,0xC4:1,0xC5:1,0xC6:1,
0xC7:1,0xC8:1,0xC9:1,0xCA:1,0xCB:1,0xCC:1,0xCD:1,0xCE:1,0xCF:1,0xD0:2,
0xD1:2,0xD2:2,0xD3:2,0xD4:2,0xD5:2,0xD6:2,0xD7:2,0xD8:2,0xD9:2,0xDA:2,
0xDB:2,0xDC:2,0xDD:2,0xDE:2,0xDF:2,0xE0:2,0xE1:2,0xE2:2,0xF0:2,0xF1:2,
0xF2:2,0xF3:2,0xF4:2,0xF5:2,0xF6:2,0xF7:2,0xF8:3,0xF9:3,0xFA:3,0xFB:3,
0xFC:3,0xFD:3,0xFE:5,0xFF:5,
}
def sz(op): return FMT.get(op,1)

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

def parse(data):
    ssz=struct.unpack_from('<I',data,0x38)[0]; soff=struct.unpack_from('<I',data,0x3C)[0]
    tsz=struct.unpack_from('<I',data,0x40)[0]; toff=struct.unpack_from('<I',data,0x44)[0]
    msz=struct.unpack_from('<I',data,0x58)[0]; moff=struct.unpack_from('<I',data,0x5C)[0]
    csz=struct.unpack_from('<I',data,0x60)[0]; coff=struct.unpack_from('<I',data,0x64)[0]
    strings=[]
    for i in range(ssz):
        o=struct.unpack_from('<I',data,soff+i*4)[0]
        _,p=read_uleb(data,o)
        s,_=decode_mutf8(data,p,len(data))
        strings.append(s)
    types=[struct.unpack_from('<I',data,toff+i*4)[0] for i in range(tsz)]
    methods=[]
    for i in range(msz):
        base=moff+i*8
        methods.append((struct.unpack_from('<H',data,base)[0], struct.unpack_from('<I',data,base+4)[0]))
    classdefs=[]
    for i in range(csz):
        base=coff+i*32
        classdefs.append((struct.unpack_from('<I',data,base)[0], struct.unpack_from('<I',data,base+24)[0]))
    return strings,types,methods,classdefs

def disasm_method(data, strings, types, methods, co, mname):
    if co==0: return
    insns_size=struct.unpack_from('<I',data,co+12)[0]
    start=co+16
    insns=struct.unpack_from('<%dH'%insns_size,data,start)
    i=0
    print(f"  --- {mname} ---")
    while i<insns_size:
        u0=insns[i]; op=u0&0xFF; n=sz(op); vA=(u0>>8)&0xFF
        if op==0x1A and i+1<insns_size:
            sidx=insns[i+1]
            if sidx<len(strings): print(f"      const-string v{vA} = {strings[sidx]!r}")
        elif op==0x1B and i+2<insns_size:
            sidx=insns[i+1]|(insns[i+2]<<16)
            if sidx<len(strings): print(f"      const-string/jumbo = {strings[sidx]!r}")
        elif op==0x12:
            lit = (u0>>12)&0xF
            if lit&8: lit-=16
            print(f"      const/4 v{(u0>>8)&0xF} = {lit}")
        elif op==0x13 and i+1<insns_size:
            lit=insns[i+1]
            if lit>=0x8000: lit-=0x10000
            print(f"      const/16 v{vA} = {lit}")
        elif op==0x14 and i+2<insns_size:
            lit=insns[i+1]|(insns[i+2]<<16)
            if lit>=0x80000000: lit-=0x100000000
            print(f"      const v{vA} = {lit}")
        elif op in (0x6E,0x6F,0x70,0x71,0x72,0x74,0x75,0x76,0x77,0x78) and i+1<insns_size:
            mref=insns[i+1]
            if mref<len(methods):
                mcls=methods[mref][0]
                if mcls<len(types):
                    print(f"      invoke {strings[types[mcls]]}->{strings[methods[mref][1]]}")
        i+=n

for dn in ['classes3.dex']:
    data=z.read(dn)
    strings,types,methods,classdefs=parse(data)
    target='Lcom/example/remotecontrol/MainActivity;'
    tidx=None
    for ti,t in enumerate(types):
        if strings[t]==target: tidx=ti; break
    if tidx is None: continue
    for (cls,cdata_off) in classdefs:
        if cls!=tidx: continue
        off=cdata_off
        sfs,off=read_uleb(data,off); ifs,off=read_uleb(data,off)
        dms,off=read_uleb(data,off); vms,off=read_uleb(data,off)
        for _ in range(sfs+ifs):
            _,off=read_uleb(data,off); _,off=read_uleb(data,off)
        # direct methods
        midx=0
        for k in range(dms):
            d,off=read_uleb(data,off); acc,off=read_uleb(data,off); co,off=read_uleb(data,off)
            midx+=d
            mname=strings[methods[midx][1]]
            disasm_method(data,strings,types,methods,co,mname)
        # virtual methods (reset midx)
        midx=0
        for k in range(vms):
            d,off=read_uleb(data,off); acc,off=read_uleb(data,off); co,off=read_uleb(data,off)
            midx+=d
            mname=strings[methods[midx][1]]
            disasm_method(data,strings,types,methods,co,mname)
