"""Riconosce se nella musica che esce dal PC c'e' una voce.

Tiene in memoria circa un secondo di audio alla volta: non salva e non invia niente.
Usa YAMNet (Google) piu' un piccolo classificatore addestrato su MUSDB18 (modelli/voce.npz).
"""
import collections
import threading
import time
import warnings
from pathlib import Path

RATE = 16000
WINDOW = 15600
EVERY = 0.2
ON, OFF = 1.0, 0.2  # soglie severe: meglio stare zitto che cantare a sproposito
MODELS = Path(__file__).with_name("modelli")


class Detector:
    def __init__(self):
        import numpy as np
        from ai_edge_litert.interpreter import Interpreter
        self.np = np
        with warnings.catch_warnings():
            warnings.simplefilter("ignore")
            self.net = Interpreter(str(MODELS / "yamnet.tflite"), num_threads=1,
                                   experimental_preserve_all_tensors=True)
        self.net.allocate_tensors()
        self.inp = self.net.get_input_details()[0]
        head = np.load(MODELS / "voce.npz")
        self.w, self.b = head["w"], float(head["b"])
        self.reset()

    def reset(self):
        self.smooth, self.on = -2.0, False

    def resample(self, x, rate):
        np = self.np
        if rate == RATE:
            return x
        n = np.arange(-48, 49)
        cut = 7400 / rate
        fir = 2 * cut * np.sinc(2 * cut * n) * np.hamming(len(n))
        x = np.convolve(x, fir, "same")
        return np.interp(np.arange(int(len(x) * RATE / rate)) * rate / RATE, np.arange(len(x)), x)

    def score(self, x):
        """Punteggio grezzo (> 0 = probabile voce) per WINDOW campioni a 16 kHz."""
        np = self.np
        peak = float(np.abs(x).max())
        if peak < 1e-4:
            return -5.0
        self.net.set_tensor(self.inp["index"], (x / peak * 0.7).astype("float32").reshape(self.inp["shape"]))
        self.net.invoke()
        a = self.net.get_tensor(101)[0].astype("float32")
        b = self.net.get_tensor(113)[0].astype("float32")
        e = self.net.get_tensor(115).astype("float32").reshape(-1)
        f = np.concatenate([a[3:].mean((0, 1)), a[3:].max((0, 1)), b.max((0, 1)), e])
        return float(f @ self.w + self.b)

    def feed(self, x):
        """Come score, ma smussato nel tempo; True se sta cantando qualcuno."""
        self.smooth += (min(4.0, max(-4.0, self.score(x))) - self.smooth) * 0.5
        self.on = self.smooth > (OFF if self.on else ON)
        return self.on


class VoiceWatcher(threading.Thread):
    """Ascolta l'uscita audio solo mentre `active` e' vero; il risultato e' in `voice`."""

    def __init__(self, log):
        super().__init__(daemon=True)
        self.log, self.active, self.voice = log, False, False

    def run(self):
        try:
            import pyaudiowpatch
            det = Detector()
        except Exception as e:
            self.log.info("Riconoscimento della voce non disponibile: %s", e)
            return
        last = None
        while True:
            if not self.active:
                time.sleep(0.2)
                continue
            try:
                self.listen(pyaudiowpatch, det)
            except Exception as e:
                if str(e) != last:
                    last = str(e)
                    self.log.info("Ascolto della voce interrotto, riprovo: %s", e)
                time.sleep(3)
            finally:
                self.voice = False

    def listen(self, pa, det):
        np = det.np
        audio = pa.PyAudio()
        stream = None
        try:
            dev = audio.get_default_wasapi_loopback()
            rate, ch = int(dev["defaultSampleRate"]), dev["maxInputChannels"]
            need = int(rate * WINDOW / RATE) + 400
            blocks = collections.deque(maxlen=need // 1024 + 3)
            heard = [time.monotonic()]

            def got(data, *_):
                blocks.append(data)
                heard[0] = time.monotonic()
                return None, pa.paContinue

            stream = audio.open(format=pa.paFloat32, channels=ch, rate=rate, input=True,
                                input_device_index=dev["index"], frames_per_buffer=1024, stream_callback=got)
            det.reset()
            opened = time.monotonic()
            while self.active:
                start = time.monotonic()
                # Niente dati, o e' passato un po': riapre, l'uscita predefinita puo' essere cambiata.
                if start - heard[0] > 2 or start - opened > 300:
                    return
                x = np.frombuffer(b"".join(list(blocks)), "float32").reshape(-1, ch)[:, :2].mean(1)
                if len(x) >= need:
                    self.voice = det.feed(det.resample(x[-need:], rate)[-WINDOW:])
                time.sleep(max(0.02, EVERY - (time.monotonic() - start)))
        finally:
            if stream:
                stream.close()
            audio.terminate()
