"""Frasi vere in italiano -> vocina di Buddy, ma comprensibile: meno saliscendi e ritmo naturale. Uscita in pronte/ (15-22). Rifarle dopo trasforma.py, che svuota la cartella."""
import wave
from concurrent.futures import ProcessPoolExecutor
from pathlib import Path
import numpy as np
from scipy.ndimage import gaussian_filter1d
from scipy.signal import butter, resample_poly, sosfilt
D = Path(__file__).resolve().parent; SR = 24000
def fai(p):
    import pyworld as pw
    n, k = map(int, p.stem.split('_')); r = np.random.default_rng(n * 31 + k)
    w = wave.open(str(p)); x = np.frombuffer(w.readframes(w.getnframes()), '<i2')[::w.getnchannels()] / 32768
    x = resample_poly(x, SR, w.getframerate()).astype(np.float64)
    f0, t = pw.harvest(x, SR, f0_floor=60, f0_ceil=420); sp = pw.cheaptrick(x, f0, t, SR); ap = pw.d4c(x, f0, t, SR); v = f0 > 0
    med = np.median(f0[v]); s = (1.17 if med > 150 else 1.34) + r.uniform(-.02, .03); b = np.arange(sp.shape[1]); q = np.minimum(b / s, b[-1]); i = q.astype(int); j = np.minimum(i + 1, b[-1]); fr = q - i
    warp = lambda m: m[:, i] * (1 - fr) + m[:, j] * fr
    sp = np.exp(warp(np.log(sp + 1e-16))); ap = np.clip(warp(ap), 1e-3, .999)
    y = np.zeros_like(f0); y[v] = np.clip(np.log(f0[v] / med), -.45, .45) * 1.45; seg = np.flatnonzero(np.diff(np.r_[0, v, 0]))
    for a, e in zip(seg[::2], seg[1::2]):
        y[a:e] += r.uniform(-.05, .08); y[a:e] = gaussian_filter1d(y[a:e], 2, mode='nearest')
        if e == seg[-1] and e - a > 15: y[a:e] += (-.2 if k == 16 else .22) * np.linspace(0, 1, e - a)
    f = np.where(v, np.clip((350 if k == 16 else 410) * np.exp(y), 230, 760), 0)
    z = pw.synthesize(f, np.ascontiguousarray(sp), np.ascontiguousarray(ap), SR, 5.0 / (.94 if k == 16 else 1.0))
    z = sosfilt(butter(2, 200, 'highpass', fs=SR, output='sos'), z); on = np.flatnonzero(np.abs(z) > np.abs(z).max() * .02); z = z[max(0, on[0] - 200):on[-1] + 1500]
    e = np.sqrt(np.convolve(z * z, np.ones(1200) / 1200, 'same')) + .08 * np.abs(z).max(); z = z / e ** .35
    z = np.tanh(1.5 * z / np.abs(z).max()); z *= .95 / np.abs(z).max(); z[:120] *= np.linspace(0, 1, 120); z[-1200:] *= np.linspace(1, 0, 1200)
    (D / 'pronte' / f'{k:02d}_{n:03d}.raw').write_bytes((z * 32767).astype('<i2').tobytes()); return k, len(z) / SR, float(np.median(f[v]))
if __name__ == '__main__':
    for f in (D / 'pronte').glob('*.raw'):
        if int(f.name[:2]) >= 15: f.unlink()
    with ProcessPoolExecutor(6) as p: R = list(p.map(fai, sorted((D / 'grezze_it').glob('*.wav'))))
    print(len(R), 'frasi, durata %.1f-%.1f s' % (min(q[1] for q in R), max(q[1] for q in R)), 'tono %.0f Hz' % np.mean([q[2] for q in R]))
