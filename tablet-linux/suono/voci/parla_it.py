"""Legge frasi_it.txt con Piper (voce it_IT-paola-medium, CC0) -> grezze_it/NNN_tipo.wav. uso: python-con-piper parla_it.py modello.onnx"""
import sys,wave
from pathlib import Path
from piper import PiperVoice,SynthesisConfig
D=Path(__file__).resolve().parent; o=D/'grezze_it'; o.mkdir(exist_ok=True); [f.unlink() for f in o.glob('*.wav')]; v=PiperVoice.load(sys.argv[1]); n=0
for r in (D/'frasi_it.txt').read_text('utf-8').split('\n'):
    if '|' not in r: continue
    k,t=r.strip().split('|',1)
    for L in (1.0,1.12):
        with wave.open(str(o/f'{n:03d}_{k}.wav'),'wb') as w: v.synthesize_wav(t,w,syn_config=SynthesisConfig(length_scale=L,noise_scale=.6,noise_w_scale=.35))
        n+=1
print(n)
