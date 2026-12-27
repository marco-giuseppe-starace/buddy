"""Disegna buddy.ico: la faccia di Buddy davanti al tramonto anni '80."""
from PIL import Image, ImageDraw, ImageFilter
N=1024; C=(45,230,255)
def fai(piccola):
    im=Image.new('RGB',(N,N)); d=ImageDraw.Draw(im); H=690
    for y in range(N):
        t=min(1,y/H); d.line((0,y,N,y),fill=(int(24+190*t**2),int(8+40*t**2),int(66+90*t)) if y<H else (30,6,66))
    if not piccola:
        sole=Image.new('RGB',(N,N)); s=ImageDraw.Draw(sole)
        for y in range(N): t=(y-150)/600; s.line((0,y,N,y),fill=(255,int(225-185*min(1,max(0,t))),int(70+90*min(1,max(0,t)))))
        m=Image.new('L',(N,N)); e=ImageDraw.Draw(m); e.ellipse((192,130,832,770),fill=255); e.rectangle((0,H,N,N),fill=0)
        for i,y in enumerate(range(450,H,62)): e.rectangle((0,y,N,y+10+i*7),fill=0)
        im.paste(sole,(0,0),m)
        for i in range(-12,13): d.line((N/2+i*46,H,N/2+i*230,N),fill=(255,60,210),width=7)
        for y in (H,735,800,900): d.line((0,y,N,y),fill=(255,60,210),width=8)
    occhi=[(150,300,470,740),(554,300,874,740)] if not piccola else [(110,230,480,740),(544,230,914,740)]
    for b in occhi: d.rounded_rectangle((b[0]-34,b[1]-34,b[2]+34,b[3]+34),130,fill=(16,6,44))
    luce=Image.new('RGB',(N,N)); l=ImageDraw.Draw(luce)
    for b in occhi: l.rounded_rectangle(b,100,fill=C)
    from PIL import ImageChops
    im=ImageChops.screen(im,luce.filter(ImageFilter.GaussianBlur(38)).point(lambda v:int(v*.6))); d=ImageDraw.Draw(im)
    for b in occhi:
        d.rounded_rectangle(b,100,fill=(10,190,226)); d.rounded_rectangle((b[0]+44,b[1]+44,b[2]-44,b[3]-44),66,fill=(90,240,255))
        if not piccola:
            for y in range(b[1]+50,b[3]-30,48): d.line((b[0]+14,y,b[2]-14,y),fill=(10,160,200),width=9)
    w=46 if piccola else 34; d.arc((392,700,632,880),25,155,fill=(16,6,44),width=w+34); d.arc((392,700,632,880),25,155,fill=C,width=w)
    m=Image.new('L',(N,N)); ImageDraw.Draw(m).rounded_rectangle((8,8,N-9,N-9),210,fill=255); o=im.convert('RGBA'); o.putalpha(m)
    if not piccola: ImageDraw.Draw(o).rounded_rectangle((20,20,N-21,N-21),200,outline=(255,80,200,255),width=22)
    return o
G,P=fai(False),fai(True); mis=[256,128,64,48,32,24,20,16]
L=[(P if s<=32 else G).resize((s,s),Image.LANCZOS) for s in mis]
L[0].save('buddy.ico',sizes=[(s,s) for s in mis],append_images=L[1:])
f=Image.new('RGB',(640,280),(240,240,240)); x=10
for i in L[:1]+L[2:5]+L[7:]: f.paste(i,(x,10),i); x+=i.width+16
f.save('icona.png')
