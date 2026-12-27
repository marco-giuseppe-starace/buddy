"""Musica nella Scrivania: il riquadro compare, le barre si muovono, il titolo scorre senza uscire, poi sparisce pulito. uso: prova_musica.py programma immagine"""
import os,socket,subprocess,sys,time,shutil
from PIL import Image,ImageChops
d='/tmp/buddymusica'; shutil.rmtree(d,ignore_errors=True); os.makedirs(d); fb=d+'/fb'; open(fb,'wb').write(bytes(2048000)); male=[]
open(d+'/news','w',encoding='utf-8').write(''.join(f'<item><title>{x}</title></item>' for x in ['Titolo di prova molto lungo per vedere se le tre righe piccole bastano a contenere una notizia vera di videogiochi','Seconda notizia corta']))
p=subprocess.Popen([sys.argv[1]],env={**os.environ,'BUDDY_FB':fb,'BUDDY_DIR':d+'/c','BUDDY_PORT':'7375','BUDDY_UDP':'7376','BUDDY_FERMO':'1','BUDDY_METEO':'true','BUDDY_NOTIZIE':'cat '+d+'/news','BUDDY_PING':'echo time=14'},stderr=open(d+'/err','w'))
foto=lambda: Image.frombytes('RGB',(800,1280),open(fb,'rb').read(),'raw','BGR;16').transpose(Image.ROTATE_270)
S='S;37;55;72;61;18.4;32;5.1;12;21:47;D:Download=3.2 MB/s;D:Upload=120 KB/s;D:Disco C=61%;D:C libero=31 GB'
Z=lambda im,x,y,w,h: im.crop((int(106+x*10/3),int(y*10/3),int(106+(x+w)*10/3),int((y+h)*10/3)))
div=lambda a,b,*q: ImageChops.difference(Z(a,*q),Z(b,*q)).getbbox() is not None
def ok(n,v):
    if not v: male.append(n)
try:
    time.sleep(1.2); c=socket.create_connection(('127.0.0.1',7375)); m=lambda s,t=.4:(c.sendall((s+'\n').encode()),time.sleep(t))
    def suona(sec,i=[0]):
        t=time.time()
        while time.time()-t<sec: i[0]+=1; m(f'A;{(i[0]*37)%100};{int(i[0]%12==0)};0',.04); i[0]%25 or m(S,0)
    m(S); m('T;10;10'); m('T;200;170',1.5); m(S,1.2); a=foto()
    m('N;Un titolo di canzone davvero molto lungo che deve scorrere - Artista Famoso',0); suona(3); b=foto(); suona(.5); b2=foto()
    ok('riquadro assente',div(a,b,5,184,310,54)); ok('barre ferme',div(b,b2,12,205,136,30)); ok('titolo fermo',div(b,b2,13,187,134,17))
    ok('titolo fuori dal riquadro',not div(b,b2,148.5,184,166,54) and not div(b,b2,0,184,11,54)); ok('carte sopra toccate',not div(b,b2,160,42,155,72))
    m('N;Corta - Tizio',0); m('T;80;215',0); suona(1); e=foto(); ok('tocco sulla musica cambia notizia',not div(b,e,165,198,145,38))
    m('T;240;215',0); suona(.6); f=foto(); ok('tocco sulle notizie',div(e,f,165,198,145,38))
    m('A;-1;0;0',2.5); g=foto(); ok('sparito troppo presto',not div(f,g,160,184,155,12)); m('N;',0); time.sleep(6); m('T;240;215',.6); m(S,1.2); h=foto(); ok('non torna come prima',not div(a,h,0,184,320,56)); ok('sotto non pulito',not div(a,h,0,114,320,6))
    ok('chiuso',p.poll() is None)
finally: p.terminate(); p.wait()
s=Image.new('RGB',(1280,1600)); s.paste(b,(0,0))
for i,x in enumerate((a,e,f,h)): s.paste(x.resize((640,400)),(i%2*640,800+i//2*400))
s.save(sys.argv[2]); print('musica: errori',male or 'nessuno',open(d+'/err').read()[:900])
