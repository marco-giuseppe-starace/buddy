"""Quanto si capisce la vocina: la fa ascoltare a un riconoscitore (faster-whisper) e confronta le parole"""
import re,difflib,numpy as np
from pathlib import Path
from faster_whisper import WhisperModel
from scipy.signal import resample_poly
D=Path(__file__).resolve().parent; T=[r.split('|',1)[1].strip() for r in (D/'frasi_it.txt').read_text('utf-8').split('\n') if '|' in r]; m=WhisperModel('small',device='cpu',compute_type='int8',cpu_threads=6)
N=lambda s:re.sub(r'[^a-zàèéìòù ]','',s.lower()).split(); tot=[]
for f in sorted((D/'pronte').glob('*.raw')):
    k,n=map(int,f.stem.split('_'))
    if k<15 or n%2: continue
    x=resample_poly(np.frombuffer(f.read_bytes(),'<i2')/32768,2,3).astype('float32'); x=np.r_[np.zeros(4000,'f4'),x,np.zeros(8000,'f4')]
    h=' '.join(s.text for s in m.transcribe(x,language='it',beam_size=3)[0]).strip(); q=difflib.SequenceMatcher(None,' '.join(N(T[n//2])),' '.join(N(h))).ratio(); tot.append(q); print('%3d%% %s -> %s'%(q*100,T[n//2],h))
print('media %.0f%%'%(100*np.mean(tot)))
