"""Aggiorna sul tablet, via Wi-Fi, l'app o un altro file. Uso: installa.py [file percorso_remoto processo]"""
import hashlib,subprocess,sys
from pathlib import Path
T=Path(__file__).resolve().parent.parent; sys.path.insert(0,str(T.parent/'esp32')); import tablet
f,r,p=(sys.argv[1:4] if len(sys.argv)>3 else (T/'app/tablet/buddy','/usr/local/bin/buddy','buddy'))
d=Path(f).read_bytes(); h=hashlib.sha256(d).hexdigest(); ip=(tablet.find(3) or sys.exit('Tablet non trovato in rete'))[0]
c=[x.replace('monitor','manutenzione') if x.endswith('monitor') else x for x in tablet.command(ip)]
o=subprocess.run(c+[f'head -c {len(d)} > {r}.nuovo && echo "{h}  {r}.nuovo" | sha256sum -c && chmod 755 {r}.nuovo && cp -p {r} {r}.vecchio && sync && mv {r}.nuovo {r} && sync && killall {p}; sleep 2; pidof {p}; cat /run/buddy.log'],input=d,capture_output=True,timeout=50)
print(o.stdout.decode(),o.stderr.decode()[-300:])
