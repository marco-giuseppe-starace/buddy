"""manda.py file... -- comando : copia i file in /tmp del tablet (solo memoria) ed esegue il comando"""
import io,subprocess,sys,tarfile
from pathlib import Path
sys.path.insert(0,str(__import__('pathlib').Path(__file__).resolve().parents[1]/'esp32')); import tablet
def esegui(cmd,dati=b'',t=50):
    ip=(tablet.find(3) or sys.exit('Tablet non trovato in rete'))[0]; c=[x.replace('monitor','manutenzione') if x.endswith('monitor') else x for x in tablet.command(ip)]
    return subprocess.run(c+[cmd],input=dati,capture_output=True,timeout=t)
def manda(files,script,t=50):
    b=io.BytesIO()
    with tarfile.open(fileobj=b,mode='w') as z:
        for f in files:
            i=tarfile.TarInfo(Path(f).name); d=Path(f).read_bytes(); i.size=len(d); i.mode=0o755; z.addfile(i,io.BytesIO(d))
        d=('cd /tmp/occhi\n'+script).encode(); i=tarfile.TarInfo('s.sh'); i.size=len(d); z.addfile(i,io.BytesIO(d))
    return esegui('mkdir -p /tmp/occhi; tar x -C /tmp/occhi; sh /tmp/occhi/s.sh',b.getvalue(),t)
if __name__=='__main__':
    k=sys.argv.index('--'); r=manda(sys.argv[1:k],' '.join(sys.argv[k+1:])); sys.stdout.buffer.write(r.stdout+r.stderr[-800:])
