import os,socket,subprocess,sys,time,shutil
from PIL import Image
d='/tmp/buddyatt'; shutil.rmtree(d,ignore_errors=True); os.makedirs(d); fb=d+'/fb'; open(fb,'wb').write(bytes(800*1280*2))
p=subprocess.Popen([sys.argv[1]],env={**os.environ,'BUDDY_FB':fb,'BUDDY_DIR':d+'/c','BUDDY_PORT':'7398','BUDDY_UDP':'7397'},stderr=open(d+'/err','w'))
S='S;37;55;2;50;10;32;2;8;21:47;F:CPU=1240\n'; N=['Paint 3D strano','Google Chrome','Fortnite','VS Code','Word','Excel','PowerPoint','WhatsApp','Outlook','YouTube','Blender','Esplora file','PowerShell','Impostazioni','Teams','ChatGPT','Steam','Spotify']
ims=[]
try:
    time.sleep(1); c=socket.create_connection(('127.0.0.1',7398))
    for i,n in enumerate(N):
        for _ in range(5): c.sendall((S+f'V;1;0;0;0;\nK;322000\nW;{i};2;{n}\n').encode()); time.sleep(.4)
        ims.append(Image.frombytes('RGB',(800,1280),open(fb,'rb').read(),'raw','BGR;16').transpose(Image.ROTATE_270))
    print('vivo',p.poll() is None)
finally: p.terminate(); p.wait()
print(open(d+'/err').read()[:1500]); w,h=480,300; s=Image.new('RGB',(w*4,h*5))
for i,m in enumerate(ims): s.paste(m.resize((w,h),Image.LANCZOS),(i%4*w,i//4*h))
s.save(sys.argv[2])
