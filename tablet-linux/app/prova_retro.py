"""Menu anni '80: avviso, barra del volume, rotazione, uscita, griglia che scorre. uso: prova_retro.py programma immagine"""
import os,socket,subprocess,sys,time,shutil
from PIL import Image
d='/tmp/buddyretro'; shutil.rmtree(d,ignore_errors=True); os.makedirs(d); fb=d+'/fb'; open(fb,'wb').write(bytes(2048000)); male=[]
def avvia(**e): return subprocess.Popen([sys.argv[1]],env={**os.environ,'BUDDY_FB':fb,'BUDDY_DIR':d+'/c','BUDDY_PORT':'7371','BUDDY_UDP':'7372',**e},stderr=open(d+'/err','a'))
raw=lambda: open(fb,'rb').read()
foto=lambda b: Image.frombytes('RGB',(800,1280),b,'raw','BGR;16').transpose(Image.ROTATE_270)
lati=lambda b: b[:107*1600]+b[1174*1600:]
def ok(n,v): 
    if not v: male.append(n)
def giro(fermo):
    p=avvia(**({'BUDDY_FERMO':'1'} if fermo else {})); time.sleep(1.2); c=socket.create_connection(('127.0.0.1',7371)); m=lambda s,t=.5:(c.sendall((s+'\n').encode()),time.sleep(t))
    m('T;10;10',.9); a=raw(); ims=[]
    if fermo:
        senza=lambda b: b''.join(b[r*1600:r*1600+1600] for r in range(1280) if r<100 or r>420)   # senza orologio
        m('M;Fatto: prova avviso'); b=raw(); ims.append(foto(b)); ok('avviso assente',a!=b); time.sleep(4); ok('avviso non ripulito',senza(raw())==senza(a))
        m('T;150;20'); b=raw(); ims.append(foto(b)); ok('barra volume assente',lati(b)!=lati(a)); time.sleep(2); ok('barra volume non ripulita',lati(raw())==lati(a))
        m('T;40;20'); ims.append(foto(raw())); m('T;40;20'); ok('rotazione',lati(raw())==lati(a))
        m('T;40;80',.8); ok('lati sporchi in Monitor',not any(lati(raw()))); ims.append(foto(raw()))
    else:
        time.sleep(.5); ok('griglia ferma',a!=raw()); m('M;Avviso con griglia',2); time.sleep(3.5); ims.append(foto(raw()))
    ok('programma chiuso',p.poll() is None); p.terminate(); p.wait(); return ims
ims=giro(True)+giro(False); s=Image.new('RGB',(1280*3//2,800))
for i,m in enumerate(ims): s.paste(m.resize((640,400)),(i%3*640,i//3*400))
s.save(sys.argv[2]); print('retro: errori',male or 'nessuno',open(d+'/err').read()[:600])
