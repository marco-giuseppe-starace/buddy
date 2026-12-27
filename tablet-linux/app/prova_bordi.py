"""Tocca dentro e fuori dai tasti: fuori non deve succedere niente. uso: prova_bordi.py programma"""
import os,socket,subprocess,sys,time,shutil
d='/tmp/buddybordi'; shutil.rmtree(d,ignore_errors=True); os.makedirs(d); fb=d+'/fb'; open(fb,'wb').write(bytes(2048000))
p=subprocess.Popen([sys.argv[1]],env={**os.environ,'BUDDY_FB':fb,'BUDDY_DIR':d+'/c','BUDDY_PORT':'7392','BUDDY_UDP':'7391','BUDDY_FERMO':'1'},stderr=open(d+'/err','w'))
def img(): b=open(fb,'rb').read(); return b''.join(b[r*1600:r*1600+1600] for r in range(0,1280) if r>420)  # senza orologio (schermo girato: destra = righe basse)
X=[4,83,162,241]; casi=[(319,75,0),(319,170,0),(0,75,0),(0,170,0),(0,20,0),(89,20,0),(221,20,0),(81,75,0),(160,170,0),(239,75,0),(120,130,0),(200,219,0)]+[(x+k,y,1) for x in X for k in (1,38,75) for y in (42,83,124,132,170,214)]
male=0
try:
    time.sleep(1); c=socket.create_connection(('127.0.0.1',7392)); c.sendall(b'F;4\nT;10;10\n'); time.sleep(.7); menu=img()
    for x,y,deve in casi:
        c.sendall(b'T;%d;%d\n'%(x,y)); time.sleep(.3); a=img()!=menu
        if a!=bool(deve): male+=1; print('SBAGLIATO',x,y,deve)
        if a: c.sendall(b'T;160;10\n'); time.sleep(.3)
        if img()!=menu: c.sendall(b'T;10;10\n'); time.sleep(.4)
        if img()!=menu: print('menu non tornato dopo',x,y); break
    print('bordi: casi',len(casi),'sbagliati',male,'vivo',p.poll() is None)
finally: p.terminate(); p.wait()
print(open(d+'/err').read()[:800])
