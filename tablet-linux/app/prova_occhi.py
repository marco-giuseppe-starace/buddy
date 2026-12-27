"""Finge la fotocamera: segue il viso, saluta, cucu', si addormenta, occhi chiusi. uso: prova_occhi.py programma immagine"""
import os,socket,subprocess,sys,time,shutil
from PIL import Image
d='/tmp/buddyocchi'; shutil.rmtree(d,ignore_errors=True); os.makedirs(d); fb=d+'/fb'; open(fb,'wb').write(bytes(800*1280*2)); pos=d+'/pos'; open(pos,'w').write('N')
open(d+'/occhi','w').write(f'#!/bin/bash\necho "$1 $$" >> {d}/avvii\ntrap "echo fine >> {d}/avvii; exit" TERM\nwhile echo "$(<{pos})"; do sleep .1; done\n'); os.chmod(d+'/occhi',0o755)
p=subprocess.Popen([sys.argv[1]],env={**os.environ,'BUDDY_FB':fb,'BUDDY_DIR':d+'/c','BUDDY_PORT':'7394','BUDDY_UDP':'7393','BUDDY_FRETTA':'40','BUDDY_OCCHI':d+'/occhi'},stderr=open(d+'/err','w'))
S=b'S;37;55;2;50;10;32;2;8;21:47;F:CPU=1240\nV;1;0;0;0;\n'; ims=[]
def viso(s):
    open(pos+'n','w').write(s); os.rename(pos+'n',pos)
def shot(): ims.append(Image.frombytes('RGB',(800,1280),open(fb,'rb').read(),'raw','BGR;16').transpose(Image.ROTATE_270).resize((640,400)))
def vai(s,extra=b''):
    t=time.time()
    while time.time()-t<s: c.sendall(S+extra); time.sleep(.2)
try:
    time.sleep(1); c=socket.create_connection(('127.0.0.1',7394)); vai(1.5)
    viso('F -80 -20 35 200'); vai(1.2); shot()              # arrivo: festa
    vai(3); shot()                                         # guarda a sinistra
    viso('F 80 20 35 200'); vai(1.5); shot()
    for i in range(2): viso('N'); vai(1.2); viso('F 0 0 35 200'); vai(.9)
    shot(); vai(2.5); viso('F 0 0 80 300'); vai(.8); shot()   # cucu', vicinissimo
    viso('N'); vai(7); shot(); viso('F 0 0 35 200')
    vai(1.5,b'W;3;2;VS Code\n'); shot()
    c.sendall(b'T;10;10\n'); time.sleep(.6); shot(); c.sendall(b'T;244;20\n'); time.sleep(.6); shot(); c.sendall(b'T;277;170\n'); vai(1.2); shot()
    print('vivo',p.poll() is None,'avvii:',open(d+'/avvii').read().split('\n'),'scelta:',open(d+'/c/vista').read().strip())
finally: p.terminate(); p.wait()
print(open(d+'/err').read()[:1500]); s=Image.new('RGB',(1920,1600)); [s.paste(m,(i%3*640,i//3*400)) for i,m in enumerate(ims)]; s.save(sys.argv[2])
