# Draws the project logo (original artwork, MIT): docs/logo.png and the installer header res/logo_setup.bgra
# (8-byte header width, height, then BGRA). Needs Pillow. Fonts: res/fonts (SIL OFL).
from PIL import Image, ImageDraw, ImageFont, ImageFilter, ImageChops
import sys
import os
R=os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))),'res')+'/'
ANTON=R+'fonts/Anton-Regular.ttf'; BAR=R+'fonts/BarlowSemiCondensed-SemiBold.ttf'
SK=0.22  # italic slant

def grad(w,h,stops):
    g=Image.new('RGB',(1,h))
    for y in range(h):
        t=y/(h-1)
        for i in range(len(stops)-1):
            t0,c0=stops[i]; t1,c1=stops[i+1]
            if t0<=t<=t1:
                f=(t-t0)/(t1-t0) if t1>t0 else 0
                g.putpixel((0,y),tuple(int(c0[k]+(c1[k]-c0[k])*f) for k in range(3))); break
    return g.resize((w,h))

def word(text,size,stops,outline,ext_col,ext=10,track=0,stroke=5):
    f=ImageFont.truetype(ANTON,size)
    # mask of the text with tracking
    widths=[f.getbbox(c)[2]-f.getbbox(c)[0] if c!=' ' else size*0.25 for c in text]
    W=int(sum(f.getlength(c) for c in text)+track*len(text)+size); H=int(size*1.5)
    m=Image.new('L',(W,H),0); d=ImageDraw.Draw(m); x=size*0.1
    for c in text: d.text((x,size*0.05),c,font=f,fill=255); x+=f.getlength(c)+track
    # skew
    m=m.transform((W+int(H*SK),H),Image.AFFINE,(1,SK,-H*SK,0,1,0),resample=Image.BICUBIC)
    bb=m.getbbox(); m=m.crop((bb[0]-20,bb[1]-20,bb[2]+20+ext,bb[3]+20+ext))
    W,H=m.size
    ol=m.filter(ImageFilter.MaxFilter(stroke*2+1))
    out=Image.new('RGBA',(W,H),(0,0,0,0))
    # extrusion: stacked outline copies down-right
    for i in range(ext,0,-1):
        sh=ImageChops.offset(ol,i,i); shade=tuple(int(c*(0.55+0.45*i/ext)) for c in ext_col)
        out.paste(Image.new('RGBA',(W,H),shade+(255,)),(0,0),sh)
    out.paste(Image.new('RGBA',(W,H),outline+(255,)),(0,0),ol)
    face=grad(W,H,stops).convert('RGBA')
    # top-left highlight band
    out.paste(face,(0,0),m)
    hl=Image.new('L',(W,H),0); ImageDraw.Draw(hl).rectangle((0,0,W,int(H*0.40)),fill=55)
    hl=ImageChops.multiply(hl,m.filter(ImageFilter.MinFilter(5)))
    out.paste(Image.new('RGBA',(W,H),(255,255,240,255)),(0,0),hl)
    return out

def banner(text,h,col,txtcol):
    f=ImageFont.truetype(BAR,int(h*0.62)); tw=int(f.getlength(text))+int(h*1.4)
    im=Image.new('RGBA',(tw+h,h),(0,0,0,0)); d=ImageDraw.Draw(im)
    sl=int(h*SK*1.6)
    d.polygon([(sl,0),(tw+sl,0),(tw,h),(0,h)],fill=col)
    d.polygon([(sl+4,4),(tw+sl-4,4),(tw-4,h-4),(4,h-4)],outline=(255,215,90),width=2)
    x=(tw-f.getlength(text))/2+sl/2; d.text((x,h*0.14),text,font=f,fill=txtcol)
    return im

GOLD=[(0,(255,248,190)),(0.45,(255,206,60)),(0.55,(240,150,20)),(1,(190,60,10))]
RED=[(0,(255,150,120)),(0.45,(235,40,30)),(0.55,(190,20,15)),(1,(110,0,0))]
def logo(bg=None):
    ico=Image.open(R+'ssf2t.ico'); ico.size=(256,256); ico=ico.convert('RGBA').resize((230,230),Image.LANCZOS)
    a=word('SUPER STREET FIGHTER II',118,GOLD,(70,10,0),(60,8,0),ext=9,track=2)
    b=word('TURBO',150,RED,(255,214,80),(70,0,0),ext=11,track=4,stroke=5)
    c=banner('DOS EDITION  REMASTERED',58,(150,18,12),(255,240,210))
    W=40+230+30+max(a.size[0],b.size[0]+c.size[0])+40; H=40+a.size[1]+b.size[1]-18+20
    im=Image.new('RGBA',(W,H),bg or (0,0,0,0))
    im.alpha_composite(ico,(40,(H-230)//2))
    x=300; im.alpha_composite(a,(x,30)); yb=30+a.size[1]-28
    im.alpha_composite(b,(x+30,yb)); im.alpha_composite(c,(x+30+b.size[0]-10,yb+b.size[1]//2-20))
    return im
import os, struct
ROOT=os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
l=logo(); l.save(ROOT+'/docs/logo.png')
s=l.resize((int(l.size[0]*124/l.size[1]),124),Image.LANCZOS)
open(ROOT+'/res/logo_setup.bgra','wb').write(struct.pack('<II',*s.size)+s.tobytes('raw','BGRA'))
