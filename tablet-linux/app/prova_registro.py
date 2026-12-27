"""Pagina Claude: righe, esiti, comando completo spento/acceso, righe rotte, stato, uscita. uso: prova_registro.py programma immagine"""
import os,socket,subprocess,sys,time,shutil
from PIL import Image
d='/tmp/buddyreg'; shutil.rmtree(d,ignore_errors=True); os.makedirs(d+'/c'); fb=d+'/fb'; male=[]; ims=[]
foto=lambda: Image.frombytes('RGB',(800,1280),open(fb,'rb').read(),'raw','BGR;16').transpose(Image.ROTATE_270)
S='S;37;55;72;61;18.4;32;5.1;12;21:47;D:Download=3.2 MB/s'
def ok(n,v):
    if not v: male.append(n)
R=lambda *c:'C;R;'+'\x1f'.join(map(str,c))
def giro(pieno):
    open(fb,'wb').write(bytes(2048000)); open(d+'/c/funzioni','w').write(f'comandi={pieno}\n')
    p=subprocess.Popen([sys.argv[1]],env={**os.environ,'BUDDY_FB':fb,'BUDDY_DIR':d+'/c','BUDDY_PORT':'7377','BUDDY_UDP':'7378','BUDDY_FERMO':'1','BUDDY_METEO':'true','BUDDY_NOTIZIE':'true','BUDDY_PING':'true'},stderr=open(d+'/err','a'))
    try:
        time.sleep(1.2); c=socket.create_connection(('127.0.0.1',7377)); m=lambda s,t=.4:(c.sendall((s+'\n').encode()),time.sleep(t))
        def letto():
            c.setblocking(False); b=b''
            try: b=c.recv(65536)
            except BlockingIOError: pass
            c.setblocking(True); return b
        m(S); ok('chiede a pagina chiusa',b'CLA' not in letto()); m('T;10;10'); 
        if not pieno: ims.append(foto())
        letto(); m('T;120;80',.6); r=letto(); ok(f'richiesta {r}',b'P;2' in r and b'CLA;%d;0'%pieno in r)
        for x in ('C;Z','C;S;1;esp32','C','C;','C;R','C;R;','C;S','C;R;1\x1f2','C;R;'+'\x1f'*9,'C;S;9','C;S;1;esp32'): m(x,.02)
        F=['x']*13
        T=[('Legge','scrivania.inc'),('Modifica','prepara.py'),('Esegue',"Compila l'app per il tablet"),('Cerca','titolo canzone'),('Web','Open-Meteo codici meteo'),('Apre','open-meteo.com'),('Scrive','prova_registro.py'),('Esegue','Una descrizione molto lunga che non ci sta tutta nella riga e quindi va a capo, ma dopo la seconda riga si taglia con i puntini'),('Delega','Cerca i file'),('Servizio','docs: read'),('Esegue','Prova la musica'),('Chiede','aspetta la tua risposta')]
        for i,(v,t) in enumerate(T): m(R(i+1,[1,2,1,3][i%4] if i<10 else 0,f'23:{40+i}',v,t,('cd ~/app && python3 prova.py --porta 7377 | tail -5; ' *8 if pieno else '')),.02)
        m(S,.5); a=foto(); ims.append(a); time.sleep(.6); ok('puntini fermi',foto()!=a)
        for q in (11,12): m(R(q,1,'23:51','Esegue','Prova la musica',('ls ~ | wc -l' if pieno else '')),.05)
        m('C;S;2;esp32'); ims.append(foto()); b=foto(); letto(); m('T;150;110'); e=foto(); ims.append(e); ok('tocco riga',e!=b and b'P;' not in letto())
        if pieno: m('T;150;200'); ok('non si richiude',foto()==b)
        else: m(S,1.9); m(S,1.9); ok('avviso resta',foto()==b)
        time.sleep(3); r=letto(); ok(f'ripete {r}',b'CLA;%d;1'%pieno in r); m('T;30;20'); letto(); m(S); time.sleep(3.3); r=letto(); ok(f'uscita {r}',b'CLA' not in r)
        ok('chiuso',p.poll() is None)
    finally: p.terminate(); p.wait()
giro(0); giro(1)
s=Image.new('RGB',(1280,2000)); s.paste(ims[1],(0,0))
for i,x in enumerate((ims[0],ims[2],ims[3],ims[-1])): s.paste(x.resize((640,400)),(i%2*640,800+i//2*400))
s.save(sys.argv[2]); print('registro: errori',male or 'nessuno',open(d+'/err').read()[:900])
