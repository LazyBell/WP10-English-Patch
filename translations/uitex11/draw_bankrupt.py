# Bankruptcy (game over) title 破産 (fk 0x8d98626a, picture 0, 512x512) -> "BANKRUPT".
# Two copies: top = cracked red-to-pale fill with dark edge (solid area x 32-412, y 34-223),
# bottom = flat red layer used behind it (x 32-412, y 290-479). Both get a red glow.
import os,random,numpy as np
from PIL import Image,ImageDraw,ImageFont,ImageFilter
D=os.path.dirname(os.path.abspath(__file__))
F='/usr/share/fonts/truetype/dejavu/DejaVuSerifCondensed-Bold.ttf'
TEXT='BANKRUPT'
def fit(box):
    x0,y0,x1,y1=box; W,H=x1-x0,y1-y0
    for size in range(200,20,-1):
        f=ImageFont.truetype(F,size); bb=f.getbbox(TEXT,stroke_width=4)
        if bb[2]-bb[0]<=W and bb[3]-bb[1]<=H: break
    return f,(x0+(W-(bb[2]-bb[0]))//2-bb[0], y0+(H-(bb[3]-bb[1]))//2-bb[1]),bb
def masks(size,box):
    # render big, then stretch to fill the old title's area (tall letters like the original)
    f=ImageFont.truetype(F,160); bb=f.getbbox(TEXT,stroke_width=0)
    w,h=bb[2]-bb[0]+24,bb[3]-bb[1]+24
    def one(stroke):
        m=Image.new('L',(w,h),0); ImageDraw.Draw(m).text((12-bb[0],12-bb[1]),TEXT,font=f,fill=255,stroke_width=stroke,stroke_fill=255); return m
    x0,y0,x1,y1=box; W,H=x1-x0,y1-y0
    def place(m):
        big=Image.new('L',size,0); big.paste(m.resize((W,H),Image.LANCZOS),(x0,y0)); return big
    L=place(one(0)); O=place(one(9))
    return L,O,(y0,y1)
def build(src,dst):
    im=Image.open(src).convert('RGBA'); S=im.size
    out=Image.new('RGBA',S,(0,0,0,0))
    glowc=(193,61,40)
    for box,kind in (((36,40,408,218),'top'),((36,296,408,474),'bot')):
        L,O,(ty,by)=masks(S,box)
        g=O.filter(ImageFilter.MaxFilter(9)).filter(ImageFilter.GaussianBlur(10)).point(lambda v:int(v*0.75))
        gl=Image.new('RGBA',S,glowc+(0,)); gl.putalpha(g); out=Image.alpha_composite(out,gl)
        if kind=='bot':
            fl=Image.new('RGBA',S,(200,63,41,0)); fl.putalpha(O); out=Image.alpha_composite(out,fl); continue
        ed=Image.new('RGBA',S,(60,14,12,0)); ed.putalpha(O); out=Image.alpha_composite(out,ed)
        ys=np.arange(S[1]); t=np.clip((ys-ty)/max(1,by-ty),0,1)[:,None]
        top=np.array([200,62,55]); mid=np.array([170,85,78]); bot=np.array([238,205,200])
        col=np.where(t<0.4,top+(mid-top)*(t/0.4),mid+(bot-mid)*((t-0.4)/0.6))
        arr=np.zeros((S[1],S[0],4),np.uint8); arr[...,:3]=np.broadcast_to(col[:,None,:],(S[1],S[0],3)).astype(np.uint8); arr[...,3]=np.array(L)
        fill=Image.fromarray(arr,'RGBA')
        # cracks: thin dark lines inside the letters
        cr=Image.new('L',S,0); d=ImageDraw.Draw(cr); rnd=random.Random(7)
        for _ in range(18):
            x=rnd.randint(box[0],box[2]); y=rnd.randint(box[1],box[3]); 
            for _ in range(rnd.randint(3,7)):
                nx=x+rnd.randint(-22,22); ny=y+rnd.randint(-16,16); d.line((x,y,nx,ny),fill=rnd.randint(120,200),width=2); x,y=nx,ny
        cr=Image.fromarray((np.array(cr).astype(int)*np.array(L)//255).astype(np.uint8))
        crl=Image.new('RGBA',S,(70,18,16,0)); crl.putalpha(cr)
        fill=Image.alpha_composite(fill,crl); out=Image.alpha_composite(out,fill)
    out.save(dst)
for s in ('High','Middle'): build(D+f'/{s}_8d98626a_orig.png',D+f'/{s}_8d98626a_new.png')
print('ok')
