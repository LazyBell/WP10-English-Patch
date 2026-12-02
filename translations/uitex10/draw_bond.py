# Race result jockey popup "絆レベルUP!" (fk 0xb545f6f7, 1024x128, text at x 730-950 y 10-50) -> "Bond Lv UP!". Same texture in High and Middle.
import numpy as np
from PIL import Image,ImageDraw,ImageFont,ImageFilter
import os,sys; D=os.path.dirname(os.path.abspath(__file__)); SRC=D+'/High_b545f6f7_orig.png'; F='/usr/share/fonts/truetype/google-fonts/ofl/montserrat/Montserrat-Italic[wght].ttf'
def draw(text,box=(722,4,958,60)):
    im=Image.open(SRC).convert('RGBA'); a=np.array(im)
    x0,y0,x1,y1=box
    a[0:64,716:962]=0   # clear old text + shadow (icons start at ~965, arrow is below y 64)
    W,H=x1-x0,y1-y0
    for size in range(60,10,-1):
        f=ImageFont.truetype(F,size); f.set_variation_by_name('ExtraBold Italic') if hasattr(f,'set_variation_by_name') else None
        bb=f.getbbox(text,stroke_width=3)
        if bb[2]-bb[0]<=W-8 and bb[3]-bb[1]<=H-6: break
    tw,th=bb[2]-bb[0],bb[3]-bb[1]
    ox=x0+(W-tw)//2-bb[0]; oy=y0+(H-th)//2-bb[1]
    L=Image.new('L',im.size,0); ImageDraw.Draw(L).text((ox,oy),text,font=f,fill=255)
    O=Image.new('L',im.size,0); ImageDraw.Draw(O).text((ox,oy),text,font=f,fill=255,stroke_width=3,stroke_fill=255)
    SH=O.filter(ImageFilter.GaussianBlur(4)).point(lambda v:min(255,int(v*0.8)))
    base=Image.fromarray(a)
    # soft dark shadow
    sh=Image.new('RGBA',im.size,(0,0,0,0)); sh.putalpha(SH); base=Image.alpha_composite(base,sh)
    # black outline
    ol=Image.new('RGBA',im.size,(10,8,0,255)); ol.putalpha(O); base=Image.alpha_composite(base,ol)
    # yellow vertical gradient fill (light top -> deep yellow bottom)
    g=np.zeros((im.size[1],im.size[0],4),np.uint8)
    ys=np.arange(im.size[1]); t=np.clip((ys-(oy+bb[1]))/max(1,th),0,1)[:,None]
    top=np.array([255,252,170]); mid=np.array([255,236,40]); bot=np.array([245,190,0])
    col=np.where(t<0.45,top+(mid-top)*(t/0.45),mid+(bot-mid)*((t-0.45)/0.55))
    g[...,:3]=col[:, None,:].repeat(im.size[0],1)[:,:,0,:] if False else np.broadcast_to(col[:,None,:],(im.size[1],im.size[0],3)).astype(np.uint8)
    g[...,3]=np.array(L)
    base=Image.alpha_composite(base,Image.fromarray(g,'RGBA'))
    print(text,'size',size)
    return base
for name,text in (('a','Bond Lv UP!'),):
    im=draw(text); [im.save(D+f'/{s}_b545f6f7_new.png') for s in ('High','Middle')]
