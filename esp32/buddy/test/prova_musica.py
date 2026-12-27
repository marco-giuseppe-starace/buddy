"""Prova il rilevatore di ritmo con segnali sintetici (senza scheda ne' audio)."""
import math, os, random, sys
sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))))
from musica import Rhythm
random.seed(1)
def run(f, secs=24):
    r, on, beats = Rhythm(), None, []
    for i in range(secs * 25):
        t = i / 25; x = r.feed(f(t), 100 + t)
        if x and on is None: on = t
        if x and x[1]: beats.append(t)
    return on, beats, x
def song(bpm, vol, floor=.45):
    return lambda t: vol * min(1, floor + .5 * math.exp(-(t % (60 / bpm)) * 9) + random.uniform(-.06, .06))
for bpm in (80, 100, 120, 140):
    for vol in (.05, .9):
        on, b, _ = run(song(bpm, vol)); got = len(b) / (24 - on) * 60
        print("OK" if abs(got - bpm) < bpm * .1 else "FAIL", f"{bpm} bpm, volume {vol}: trovati {got:.0f}")
assert run(lambda t: 0)[0] is None; print("OK silenzio")
assert run(lambda t: .8 if t < 1.5 else 0)[0] is None; print("OK notifica breve ignorata")
assert run(lambda t: song(120, .5)(t) if t < 15 else 0)[2] is None; print("OK si ferma quando finisce")
assert run(lambda t: 0 if 10 < t < 11 else song(120, .5)(t))[2]; print("OK pausa breve non lo ferma")
