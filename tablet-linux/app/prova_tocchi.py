"""Quattro tocchi di fila -> arrabbiato; poi il menu col tasto Voce. uso: prova_tocchi.py programma immagine"""
import os,socket,subprocess,sys,time,shutil
from PIL import Image
d='/tmp/buddytap'; shutil.rmtree(d,ignore_errors=True); os.makedirs(d); fb=d+'/fb'; open(fb,'wb').write(bytes(800*1280*2))
p=subprocess.Popen([sys.argv[1]],env={**os.environ,'BUDDY_FB':fb,'BUDDY_DIR':d+'/c','BUDDY_PORT':'7396','BUDDY_UDP':'7395'},stderr=open(d+'/err','w'))
S=b'S;37;55;2;50;10;32;2;8;21:47;F:CPU=1240\nV;1;0;0;0;\nW;3;2;VS Code\n'; ims=[]
def shot(): ims.append(Image.frombytes('RGB',(800,1280),open(fb,'rb').read(),'raw','BGR;16').transpose(Image.ROTATE_270).resize((640,400)))
try:
    time.sleep(1); c=socket.create_connection(('127.0.0.1',7396)); c.sendall(b'BISOGNO;0;0\n'); c.sendall(S); time.sleep(.6)
    for i in range(4):
        c.sendall(b'T;160;120\n'); time.sleep(.45); c.sendall(S); time.sleep(.15)
        if i in (0,3): time.sleep(.5); shot()
    time.sleep(5); c.sendall(S); time.sleep(.5); shot(); c.sendall(b'T;10;10\n'); time.sleep(.5); c.sendall(b'T;150;20\n'); time.sleep(.4); shot(); print('vivo',p.poll() is None)
finally: p.terminate(); p.wait()
print(open(d+'/err').read()[:1500]); s=Image.new('RGB',(1280,800)); [s.paste(m,(i%2*640,i//2*400)) for i,m in enumerate(ims)]; s.save(sys.argv[2])
