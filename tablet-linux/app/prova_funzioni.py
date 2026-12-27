"""Buddy Configurator dal lato del tablet: leggi, imposta, valori sbagliati, funzioni spente. uso: prova_funzioni.py programma immagine"""
import os,socket,subprocess,sys,time,shutil
from PIL import Image
X=sys.argv[1]; d='/tmp/buddyfunz'; shutil.rmtree(d,ignore_errors=True); os.makedirs(d); fb=d+'/fb'; open(fb,'wb').write(bytes(2048000)); male=[]
E={**os.environ,'BUDDY_FB':fb,'BUDDY_DIR':d+'/c','BUDDY_PORT':'7373','BUDDY_UDP':'7374','BUDDY_FERMO':'1','BUDDY_ORA':'15','BUDDY_METEO':'true','BUDDY_NOTIZIE':'true','BUDDY_PING':'true'}
def cmd(a,i=''): r=subprocess.run([X,a],input=i,env=E,capture_output=True,text=True,timeout=10); return r.returncode,r.stdout+r.stderr
def ok(n,v):
    if not v: male.append(n)
k,t=cmd('leggi'); base=t; ok('leggi',k==0 and t.startswith('buddy-config 1') and t.rstrip().endswith('fine') and 'cura.da=23' in t)
for b in ['x.y=1\nfine\n','cura.da=24\nfine\n','cura.da=\nfine\n','cura.da=1x\nfine\n','voce.vol10=-1\nfine\n','scrivania.citta=\nfine\n','scrivania.citta=Città\nfine\n','scrivania.lat=nan\nfine\n','scrivania.lat=95\nfine\n','../x.a=1\nfine\n','cura.da=5\n','scrivania.citta=Un nome di citta troppo lungo\nfine\n','cura.da=7\nvoce.vol10=11\nfine\n']:
    k,t=cmd('imposta',b); ok('accettato: '+b,k==1 and t.startswith('ERRORE'))
ok('file cambiati da valori sbagliati',cmd('leggi')[1]==base)
subprocess.run(['sh','-c',f'mkdir -p {d}/c; printf "bisogni=1 2 3 4\n" > {d}/c/cura'])
k,t=cmd('imposta','funzioni.m_monitor=0\nfunzioni.m_app=0\nfunzioni.m_pc=0\nfunzioni.cura=0\nfunzioni.claude=0\nfunzioni.musica=0\ncura.da=22\ncura.a=7\nscrivania.citta=San Marino\nscrivania.lat=43.94\nfine\n'); ok('imposta '+t,k==0 and t.startswith('OK 10'))
ok('rilettura','cura.da=22' in cmd('leggi')[1] and 'citta=San Marino' in cmd('leggi')[1]); ok('bisogni persi','bisogni=1 2 3 4' in open(d+'/c/cura').read())
p=subprocess.Popen([X],env=E,stderr=open(d+'/err','w')); ims=[]
def foto(): return Image.frombytes('RGB',(800,1280),open(fb,'rb').read(),'raw','BGR;16').transpose(Image.ROTATE_270)
S='S;37;55;72;61;18.4;32;5.1;12;21:47;D:Download=3.2 MB/s\n'
try:
    time.sleep(1); c=socket.create_connection(('127.0.0.1',7373)); m=lambda s,t=.5:(c.sendall((s+'\n').encode()),time.sleep(t))
    m(S+'V;2;1;1;0;Bash\nA;70;1;1\nN;Canzone - Artista',1); ims.append(foto()); ok('fascia della cura presente',not any(ims[0].crop((0,0,100,800)).convert('L').getextrema()))
    c.setblocking(False)
    try: c.recv(9999)
    except BlockingIOError: pass
    def pagina():
        r=b''
        try: r=c.recv(9999)
        except BlockingIOError: pass
        return [x for x in r.split(b'\n') if x.startswith(b'P;')]
    m('T;10;10'); pagina(); ims.append(foto())
    for x,y,v in ((40,80,b'P;2'),(280,80,b'P;7')): m(f'T;{x};{y}'); r=pagina(); ok(f'tasto {x},{y} -> {r}',r==[v]); m('T;10;10'); pagina()
    m('T;120;170'); r=pagina(); ok(f'posto vuoto {r}',r==[]); m('T;40;170'); r=pagina(); ok(f'Buddy {r}',r in([b'P;0'],[b'P;9'])or r==[b'P;0'] or not r)
    ok('chiuso',p.poll() is None)
finally: p.terminate(); p.wait()
s=Image.new('RGB',(1280,400))
for i,m in enumerate(ims[:2]): s.paste(m.resize((640,400)),(i*640,0))
s.save(sys.argv[2]); print('funzioni: errori',male or 'nessuno',open(d+'/err').read()[:600])
