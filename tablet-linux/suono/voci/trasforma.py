"""Voce di Windows -> vocina buffa: tono molto acuto con saliscendi esagerati, gola piccola, ritmo svelto. Uscita: pronte/TT_NNN.raw (24 kHz mono)."""
import shutil, sys, wave
from concurrent.futures import ProcessPoolExecutor
from pathlib import Path
import numpy as np
from scipy.ndimage import gaussian_filter1d
from scipy.signal import butter, resample_poly, sosfilt
D = Path(__file__).resolve().parent; SR = 24000

def fai(p):
    import pyworld as pw
    n, k = p.stem.split('_'); n, k = int(n), int(k); r = np.random.default_rng(n * 77 + k)
    w = wave.open(str(p)); x = np.frombuffer(w.readframes(w.getnframes()), '<i2')[::w.getnchannels()] / 32768; sr = w.getframerate()
    x = resample_poly(x, SR, sr).astype(np.float64)
    f0, t = pw.harvest(x, SR, f0_floor=60, f0_ceil=420); sp = pw.cheaptrick(x, f0, t, SR); ap = pw.d4c(x, f0, t, SR)
    v = f0 > 0
    if v.sum() < 15: return None
    # formanti piu' alte = testolina piccola
    s = r.uniform(1.22, 1.36); b = np.arange(sp.shape[1]); q = np.minimum(b / s, b[-1])
    i = q.astype(int); j = np.minimum(i + 1, b[-1]); fr = q - i
    warp = lambda m: m[:, i] * (1 - fr) + m[:, j] * fr
    sp = np.exp(warp(np.log(sp + 1e-16))); ap = np.clip(warp(ap), 1e-3, .999)
    base = r.uniform(470, 600) * (0.86 if k in (9, 11) else 1.08 if k in (1, 2, 12) else 1)
    y = np.zeros_like(f0); lg = np.log(f0[v] / np.median(f0[v])); y[v] = np.clip(lg, -.45, .45) * 1.7
    seg = np.flatnonzero(np.diff(np.r_[0, v, 0])); PENTA = [0, 2, 4, 7, 9, 12]; m = 2
    for c, (a, e) in enumerate(zip(seg[::2], seg[1::2])):
        L = 26 if k == 7 else 34                      # una nota/saltello ogni sillaba circa
        for g in range(a, e, L):
            h = min(e, g + L)
            if k == 7: m = int(np.clip(m + r.integers(-2, 3), 0, 5)); y[g:h] = PENTA[m] * np.log(2) / 12 - .2
            else: y[g:h] += r.uniform(-.17, .2)
        u = np.linspace(0, 1, e - a)
        if e - a > 25: y[a:e] += {1: .35, 3: .4, 10: .38, 9: -.35, 11: -.2}.get(k, 0) * (u - .4) * (1 if e == seg[-1] or k in (1, 3) else .4)
        y[a:e] = gaussian_filter1d(y[a:e], 2.5, mode='nearest')
    y += (.03 + (.03 if k in (7, 3) else 0)) * np.sin(2 * np.pi * 6.8 * t)
    f = np.where(v, np.clip(base * np.exp(y), 270, 1050), 0)
    z = pw.synthesize(f, np.ascontiguousarray(sp), np.ascontiguousarray(ap), SR, 5.0 / r.uniform(1.08, 1.25))
    z = sosfilt(butter(2, 260, 'highpass', fs=SR, output='sos'), z)
    # via i silenzi lunghi: parla a raffica
    e = np.sqrt(np.convolve(z * z, np.ones(480) / 480, 'same')); on = e > e.max() * .03; keep = np.ones(len(z), bool); s0 = None
    for a in range(0, len(z) + 1, 120):
        q_ = a < len(z) and on[a]
        if not q_ and s0 is None: s0 = a
        if (q_ or a >= len(z)) and s0 is not None:
            m_ = 0 if s0 == 0 or a >= len(z) else int(.055 * SR)
            if a - s0 > m_: keep[s0 + m_:a] = False
            s0 = None
    z = z[keep]
    e = np.sqrt(np.convolve(z * z, np.ones(1200) / 1200, 'same')) + .05 * np.abs(z).max(); z = z / e ** .55     # sillabe tutte ben udibili
    z = np.r_[z, np.zeros(SR // 5)]; out = z.copy()
    for d, g in ((.011, .22), (.019, .17), (.031, .13), (.047, .09), (.071, .05)): out[int(d * SR):] += g * z[:-int(d * SR)]   # stanzetta
    out = np.tanh(1.7 * out / np.abs(out).max()); out *= .95 / np.abs(out).max(); c = 200; out[:c] *= np.linspace(0, 1, c); out[-2400:] *= np.linspace(1, 0, 2400)
    out = out[:int(3.2 * SR)]
    (D / 'pronte' / f'{k:02d}_{n:03d}.raw').write_bytes((out * 32767).astype('<i2').tobytes())
    return k, len(out) / SR, float(np.median(f[v]))
if __name__ == '__main__':
    shutil.rmtree(D / 'pronte', ignore_errors=True); (D / 'pronte').mkdir()
    with ProcessPoolExecutor(6) as p: R = [q for q in p.map(fai, sorted((D / 'grezze').glob('*.wav'))) if q]
    for k in sorted({q[0] for q in R}): g = [q for q in R if q[0] == k]; print(k, len(g), 'durata %.1f-%.1f s' % (min(q[1] for q in g), max(q[1] for q in g)), 'tono medio %.0f Hz' % np.mean([q[2] for q in g]))
    print('totale', len(R), sum(f.stat().st_size for f in (D / 'pronte').iterdir()) // 1024, 'kB')
