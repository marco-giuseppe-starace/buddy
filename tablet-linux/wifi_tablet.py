"""Collega il tablet Linux al Wi-Fi. La password resta su questo PC: al tablet arriva solo la chiave calcolata."""
import sys,time,serial,hashlib,getpass,re,os
from serial.tools import list_ports
p=[x.device for x in list_ports.comports() if x.vid==0x0525]
if not p: sys.exit('Tablet Linux non trovato: controlla il cavo.')
s=serial.Serial(p[0],115200,timeout=.1); s.dtr=True; s.write(b'\nMANUTENZIONE\n'); time.sleep(.5); s.write(b'\n'); time.sleep(.3); s.read(9999)
def cmd(c,t=15):
    s.write(b'export PATH=/bin:/sbin:/usr/sbin:/usr/bin; '+c.encode()+b'; echo FI""NE\n'); o=b''; t0=time.time()
    while b'\nFINE' not in o.replace(b'\r',b'') and time.time()-t0<t: o+=s.read(4096)
    return o.decode(errors='replace').replace('\r','')
print('Cerco le reti...'); 
o=cmd('ifconfig wlan0 up; iw dev wlan0 scan | sed -n "s/^.*SSID: \\(.*\\)/RETE:\\1/p"',25)
reti=sorted({x.strip() for x in re.findall(r'^RETE:(.+)$',o,re.M) if x.strip()})
if '--prova' in sys.argv: print('reti con nome:',len(reti)); print(cmd('ls -l /root/dhcp.sh /sbin/wpa_supplicant')); sys.exit()
import subprocess
m=re.search(r'^ +SSID +: (.+?)\s*$',subprocess.run(['netsh','wlan','show','interfaces'],capture_output=True,text=True,errors='replace').stdout,re.M)
pc=m[1] if m else ''; giusta=next((r for r in reti if r in (pc,re.sub(r'[_-]?5G(Hz)?$','',pc))),None)
if giusta:
    print(f'\n*** Rete giusta, la stessa del PC: {giusta} ***')
    n=input('Premi INVIO per usare questa (o scrivi "altre"): ').strip()
    if not n: n=str(reti.index(giusta)+1)
if not giusta or not n.isdigit():
    for i,r in enumerate(reti,1): print(f'{i}. {r}')
    n=input('Numero della rete: ').strip()
if not n.isdigit() or not 1<=int(n)<=len(reti): sys.exit('Numero non valido.')
ssid=reti[int(n)-1]
if '\\x' in ssid: ssid=ssid.encode('latin1').decode('unicode_escape').encode('latin1').decode('utf8','replace')
w=getpass.getpass(f'Password di {ssid} (non si vede mentre la scrivi): ')
if not 8<=len(w)<=63: sys.exit('La password deve avere da 8 a 63 caratteri.')
k=hashlib.pbkdf2_hmac('sha1',w.encode(),ssid.encode(),4096,32).hex(); del w
C='/etc/wpa_supplicant/wpa_supplicant.conf'
cmd('umask 077; printf "ctrl_interface=/run/wpa\\nnetwork={\\nssid=%s\\npsk=%s\\n}\\n" '+ssid.encode().hex()+' '+k+' > '+C+'.n; chmod 600 '+C+'.n; mv '+C+'.n '+C+'; sync; killall wpa_supplicant udhcpc 2>/dev/null')
print('Mi collego (fino a 40 secondi)...')
for _ in range(40):
    o=cmd('iw dev wlan0 link; ip -4 addr show wlan0')
    if 'Connected to' in o and re.search(r'inet \d',o): break
    time.sleep(1)
else:
    print('NON COLLEGATO.', 'Password sbagliata.' if 'WRONG_KEY' in cmd('grep WRONG_KEY /run/wpa.log | tail -1') else 'Riprova, oppure dimmelo in chat.'); sys.exit()
r=cmd('ping -c 4 -W 3 1.1.1.1',20); m=re.search(r'(\d+) packets received',r)
print('COLLEGATO e salvato! Internet:', 'funziona' if m and int(m[1])>0 else 'non risponde')
