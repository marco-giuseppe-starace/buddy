"""Prepara i caratteri lisci (DejaVu, licenza libera) alle misure del tablet."""
import sys
from PIL import Image, ImageDraw, ImageFont
S=10/3; out=open(sys.argv[2],'w'); w=out.write
w('#pragma once\n#include <stdint.h>\nstruct Glifo { int at; int16_t w, h, ox, oy, adv; };\nstruct Carattere { int h; const uint8_t *dati; const Glifo *g; };\n')
#      altezza cella, corpo
conf=[(8,8.6),(16,13.2),(32,26.4),(26,21.5),(52,43)]
for k,(cell,em) in enumerate(conf):
    f=ImageFont.truetype(sys.argv[1],round(em*S)); a,d=f.getmetrics(); H=round(cell*S); top=(H-(a+d))/2; data=bytearray(); g=[]
    for c in range(32,127):
        im=Image.new('L',(H*3,H*3)); ImageDraw.Draw(im).text((H,H+top),chr(c),255,font=f); b=im.getbbox()
        adv=round(f.getlength(chr(c))*16)
        if not b: g.append((len(data),0,0,0,0,adv)); continue
        g.append((len(data),b[2]-b[0],b[3]-b[1],b[0]-H,b[1]-H,adv)); data+=im.crop(b).tobytes()
    w('static const uint8_t D%d[] = {%s};\n'%(k,','.join(map(str,data)))); w('static const Glifo G%d[] = {%s};\n'%(k,','.join('{%d,%d,%d,%d,%d,%d}'%x for x in g)))
w('static const Carattere CARATTERI[] = {%s};\n'%','.join('{%d,D%d,G%d}'%(round(c*S),k,k) for k,(c,_) in enumerate(conf)))
