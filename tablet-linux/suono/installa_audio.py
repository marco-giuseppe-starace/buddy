"""Installa sul tablet i moduli audio e l'avvio che li carica (copia di sicurezza in avvio.vecchio)."""
import io,subprocess,sys,tarfile
from pathlib import Path
Q=Path(__file__).resolve().parent; sys.path.insert(0,str(Q.parent.parent/'esp32')); import tablet
ip=(tablet.find(3) or sys.exit('Tablet non trovato in rete'))[0]; c=[x.replace('monitor','manutenzione') if x.endswith('monitor') else x for x in tablet.command(ip)]
b=io.BytesIO(); a=tarfile.open(fileobj=b,mode='w:gz')
for f in (Q/'moduli').iterdir(): a.add(f,'root/audio/'+f.name)
for f in (Q/'voci/pronte').glob('*.raw'): a.add(f,'usr/local/share/buddy/voci/'+f.name)
a.add(Q.parent/'finale/file/avvio','etc/zl10/avvio.nuovo'); a.close()
o=subprocess.run(c+['cd / && mkdir -p root/audio && rm -rf usr/local/share/buddy/voci && tar xz && chown -R 0:0 root/audio etc/zl10/avvio.nuovo && chmod 755 etc/zl10/avvio.nuovo root/audio/dsp && sh -n etc/zl10/avvio.nuovo && cp -p etc/zl10/avvio etc/zl10/avvio.vecchio && diff etc/zl10/avvio etc/zl10/avvio.nuovo; mv etc/zl10/avvio.nuovo etc/zl10/avvio && sync && ls -l root/audio; ls usr/local/share/buddy/voci | wc -l; df -h / | tail -1'],input=b.getvalue(),capture_output=True,timeout=110)
print(o.stdout.decode(),o.stderr.decode()[-600:])
