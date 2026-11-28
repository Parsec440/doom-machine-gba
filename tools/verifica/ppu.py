import sys, struct
from PIL import Image
def render(path, out, scale=3):
    d=open(path,'rb').read(); pal=struct.unpack('<512H',d[:0x400]); vram=d[0x400:0x400+0x18000]; oam=struct.unpack('<512H',d[0x400+0x18000:])
    def col(i): p=pal[i]; return ((p&31)<<3,((p>>5)&31)<<3,((p>>10)&31)<<3)
    img=[[None]*240 for _ in range(160)]; pri=[[9]*240 for _ in range(160)]
    # BG1: 8bpp, char base 2 (0x8000), map 0xE000, priority 2
    for y in range(160):
        for x in range(240):
            t=struct.unpack_from('<H',vram,0xE000+((y//8)*32+x//8)*2)[0]&0x3FF
            c=vram[0x8000+t*64+(y&7)*8+(x&7)]
            img[y][x]=col(c); pri[y][x]=2
    # BG0: 4bpp char 0, map 0xF000, priority 0 (index 0 trasparente)
    for y in range(160):
        for x in range(240):
            t=struct.unpack_from('<H',vram,0xF000+((y//8)*32+x//8)*2)[0]&0x3FF
            w=struct.unpack_from('<I',vram,t*32+(y&7)*4)[0]; c=(w>>(4*(x&7)))&15
            if c: img[y][x]=col(c); pri[y][x]=0
    # OBJ (prima gli ultimi: slot bassi sopra)
    for s in range(127,-1,-1):
        a0,a1,a2=oam[s*4:s*4+3]
        if a0&0x300==0x200: continue
        shape=a0>>14; size=a1>>14; dims={(0,0):(8,8),(0,1):(16,16),(0,2):(32,32),(0,3):(64,64)}[(shape,size)]
        y0=a0&255; x0=a1&511; x0-=512 if x0>=256 else 0
        tile=a2&0x3FF; bank=a2>>12; w,h=dims
        for yy in range(h):
            for xx in range(w):
                x=x0+xx; y=(y0+yy)&255
                if not(0<=x<240 and 0<=y<160): continue
                tx,ty=xx//8,yy//8; ti=tile+ty*(w//8)+tx
                wv=struct.unpack_from('<I',vram,0x10000+ti*32+(yy&7)*4)[0]; c=(wv>>(4*(xx&7)))&15
                if c and pri[y][x]>=((a2>>10)&3):
                    oc=col(256+bank*16+c)
                    if (a0>>10)&3==1:
                        bg=img[y][x]; img[y][x]=tuple(min(255,(oc[k]*11+bg[k]*5)//16) for k in range(3))
                    else: img[y][x]=oc
                    pri[y][x]=(a2>>10)&3
    im=Image.new('RGB',(240,160)); im.putdata([img[y][x] for y in range(160) for x in range(240)])
    im.resize((240*scale,160*scale),0).save(out)
for n in sys.argv[1:]: render(n+'.bin',n+'.png')
