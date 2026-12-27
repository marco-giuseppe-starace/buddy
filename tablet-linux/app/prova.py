"""Prova il programma sul PC: finge schermo e dati, fotografa ogni pagina. uso: prova.py programma cartella_immagini"""
import os, socket, subprocess, sys, time, shutil
from PIL import Image
exe, out = sys.argv[1:3]; os.makedirs(out, exist_ok=True)
d='/tmp/buddyprova'; shutil.rmtree(d, ignore_errors=True); os.makedirs(d)
fb=d+'/fb'; open(fb,'wb').write(bytes(800*1280*2))
open(d+'/meteo','w').write('{"current":{"temperature_2m":4.1,"relative_humidity_2m":85,"weather_code":2,"wind_speed_10m":3.1,"is_day":1},"daily":{"temperature_2m_max":[12.0,13.7],"temperature_2m_min":[-1.9,3.8]}}')
open(d+'/news','w',encoding='utf-8').write(''.join('<item><title><![CDATA['+x+']]></title></item>' for x in ['Titolo di prova: la città è più bella con un’“aurora” boreale sopra i tetti, e tutti corrono a guardarla dai balconi di casa','Corto']))
p=subprocess.Popen(exe.split(), env={**os.environ,'BUDDY_FB':fb,'BUDDY_DIR':d+'/cfg','BUDDY_PORT':'7399','BUDDY_METEO':'cat '+d+'/meteo','BUDDY_NOTIZIE':'cat '+d+'/news','BUDDY_PING':'echo time=18.4'}, stderr=open(d+'/err','w'))
S='S;37;55;72;61;18.4;32;5.1;12;21:47;F:CPU=1240;F:Case=890;F:GPU=1500;'+';'.join('D:'+x for x in ['Download=3.2 MB/s','Upload=120 KB/s','Disco C=61%','C libero=389 GB','Processi=312','CPU GHz=4.62','GPU W=183 W','Rete=Ethernet','Ping=12 ms','Acceso=5h 12m'])
got=b''
def shot(n):
    b=open(fb,'rb').read(); im=Image.frombytes('RGB',(800,1280),b,'raw','BGR;16').transpose(Image.ROTATE_270); im.save(f'{out}/{n}.png'); return im
def send(*l):
    global got
    c.sendall(''.join(x+'\n' for x in l).encode()); 
    time.sleep(.05)
    try: got+=c.recv(65536)
    except BlockingIOError: pass
def dati(sec,*l):
    t=time.time()
    while time.time()-t<sec: send(S,*l); time.sleep(.3)
ims=[]
try:
    time.sleep(1.2); ims.append(shot('00_scollegato'))
    c=socket.create_connection(('127.0.0.1',7399)); c.setblocking(False)
    dati(1); send('F;4'); dati(1); ims.append(shot('01_buddy'))
    dati(1.5,'V;2;1;0;3;Bash','K;123456','N;Una canzone con un titolo molto lungo che non ci sta di sicuro - Artista Famoso','A;70;1;1'); ims.append(shot('02_musica'))
    send('A;-1;0'); send('F;9'); dati(.7); ims.append(shot('03_occhiali')); send('F;8'); dati(.7); ims.append(shot('04_spirale'))
    for i,s in enumerate((0,1,2,3,5)): send(f'R;{s}'); dati(1.2,'A;60;1;0'); ims.append(shot(f'05_gara{i}'))
    send('R;-1')
    send('T;10;10'); dati(.6); ims.append(shot('10_menu')); send('T;40;20'); dati(.3); ims.append(shot('10_menu_girato')); send('T;40;20')
    for i,n in enumerate(['monitor','dettagli','audio','app','pc','luce','scrivania']):
        send(f'T;{40+79*(i%4)};{80 if i<4 else 170}'); dati(1 if n!='scrivania' else 3); ims.append(shot(f'1{i+1}_{n}'))
        if n=='app': send('T;50;80'); dati(.4); ims.append(shot('18_avviso'))
        if n=='pc': send('T;250;80'); dati(.4); ims.append(shot('19_conferma')); send('T;235;165'); dati(.3); print('spegni/sospendi ->',[x for x in got.split(b'\n') if x.startswith(b'CMD')])
        if n=='luce': send('T;40;80'); dati(.2)
        send('T;10;10'); dati(.3)
    send('T;277;170'); dati(.3)
    send('{"total":1,"running":0,"waiting":1,"msg":"x","entries":["uno","due"],"prompt":{"id":"a1","tool":"Bash","hint":"rm -rf build && make all"}}'); dati(1); ims.append(shot('20_permesso'))
    send('T;240;208'); dati(.3); print('permesso ->',[x for x in got.split(b'\n') if b'decision' in x])
    print('impostazioni:',{f:open(d+'/cfg/'+f).read() for f in os.listdir(d+'/cfg')})
    print('vivo:',p.poll() is None)
finally: p.terminate(); p.wait()
print('errori:',open(d+'/err').read()[:3000])
w,h=426,266; s=Image.new('RGB',(w*4,h*((len(ims)+3)//4)))
for i,m in enumerate(ims): s.paste(m.resize((w,h)),(i%4*w,i//4*h))
s.save(out+'/tutte.png')
