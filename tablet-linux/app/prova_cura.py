"""Buddy da accudire: richiesta, pappa, bagnetto, nanna, palla, notte. uso: prova_cura.py programma immagine giorno|notte"""
import os,socket,subprocess,sys,time,shutil
from PIL import Image
notte=sys.argv[3]=='notte'; d='/tmp/buddycura'+sys.argv[3]; shutil.rmtree(d,ignore_errors=True); os.makedirs(d); fb=d+'/fb'; open(fb,'wb').write(bytes(2048000)); P=7380+notte
p=subprocess.Popen([sys.argv[1]],env={**os.environ,'BUDDY_FB':fb,'BUDDY_DIR':d+'/c','BUDDY_PORT':str(P),'BUDDY_UDP':str(P-10),'BUDDY_ORA':'2' if notte else '15'},stderr=open(d+'/err','w'))
S=b'S;37;55;2;50;10;32;2;8;21:47;F:CPU=1240\nV;1;0;0;0;\n'; ims=[]
def shot(): ims.append(Image.frombytes('RGB',(800,1280),open(fb,'rb').read(),'raw','BGR;16').transpose(Image.ROTATE_270).resize((640,400)))
def vai(s,*l):
    for x in l: c.sendall(x.encode()+b'\n')
    t=time.time()
    while time.time()-t<s: c.sendall(S); time.sleep(min(.2,s))
def striscia(pts):
    for x,y in pts: c.sendall(b'DITO;%d;%d\n'%(x,y)); time.sleep(.035)
def bisogni(): return open(d+'/c/cura').read().replace('\n',' ') if os.path.exists(d+'/c/cura') else '-'
try:
    time.sleep(1); c=socket.create_connection(('127.0.0.1',P)); vai(1.2)
    if notte:
        vai(1.5); shot(); vai(1,'T;160;120','CURA;0'); shot(); vai(1,'MARG;215'); shot(); vai(.6,'T;160;120'); shot(); vai(1,'MARG;215'); shot()
    else:
        shot(); vai(2.5,'T;160;120'); vai(.35,'BISOGNO;0;90'); shot(); vai(2.4); shot()
        vai(.8,'T;160;120'); shot(); vai(1.1,'T;70;150'); shot(); vai(1.6); vai(2.5,'T;160;150'); vai(2.4,'T;250;150'); shot(); vai(1); shot(); vai(2.5); print('dopo pappa',bisogni())
        vai(.8,'MARG;130'); shot(); W=[(x if r%2 else 320-x,44+r*12) for r in range(9) for x in range(66,256,16)]; striscia(W[:50]); shot(); striscia(W[50:]+W+W); c.sendall(b'DITO;-1;0\n'); vai(1); shot(); vai(3); print('dopo bagno',bisogni())
        vai(2.5,'BISOGNO;1;60','MARG;80'); shot(); vai(.8,'T;160;100'); print('dopo nanna',bisogni())
        vai(.5,'MARG;170'); shot(); t=time.time(); n=0
        while time.time()-t<16 and n<400:
            n+=1; c.sendall(b'DITO;%d;%d\n'%(40+n*37%240,60+n*23%100)); time.sleep(.04)
            if n==120: shot()
        c.sendall(b'DITO;-1;0\n'); vai(.6); shot(); vai(.8,'T;10;10'); shot(); vai(.8,'T;277;170'); print('fine',bisogni())
    print(sys.argv[3],'vivo',p.poll() is None)
finally: p.terminate(); p.wait()
print(open(d+'/err').read()[:1200]); s=Image.new('RGB',(1920,400*((len(ims)+2)//3))); [s.paste(m,(i%3*640,i//3*400)) for i,m in enumerate(ims)]; s.save(sys.argv[2])
