"""Capisce se il PC sta suonando musica e ne segue il ritmo.

Legge il livello del volume di ogni app (come il mixer di Windows). Mentre c'e' musica
voce.py ne ascolta circa un secondo alla volta per capire se qualcuno canta.
"""
import threading
import time

from voce import VoiceWatcher

RATE = 25          # letture al secondo
START, STOP = 4.0, 2.0  # secondi di suono per iniziare, di silenzio per smettere
SILENCE = 0.01
# Chiamate e notifiche non fanno ballare.
IGNORE = ("teams", "zoom", "discord", "whatsapp", "skype", "slack", "webex", "msedgewebview2")


class Rhythm:
    """feed(picco, ora) -> None se non c'e' musica, altrimenti (livello 0-100, battito)."""

    def __init__(self):
        self.first = self.loud = None
        self.lo = self.hi = self.slow = self.prev = 0.0
        self.beat_at = 0.0

    def feed(self, peak, now):
        if peak > SILENCE:
            if self.first is None:
                self.first, self.lo, self.hi, self.slow = now, peak, peak, peak
            self.loud = now
        elif self.first is not None and now - self.loud > STOP:
            self.first = None
        if self.first is None:
            return None
        # Scala adattiva: funziona uguale a volume basso o alto.
        self.hi = max(peak, self.hi - (self.hi - self.lo) * 0.012)
        self.lo = min(peak, self.lo + (self.hi - self.lo) * 0.012)
        span = max(self.hi - self.lo, 0.12 * self.hi, 0.005)
        level = min(1.0, max(0.0, (peak - self.lo) / span))
        beat = level > 0.55 and level - self.slow > 0.18 and level > self.prev and now - self.beat_at > 0.28
        if beat:
            self.beat_at = now
        self.slow += (level - self.slow) * 0.25
        self.prev = level
        return (int(level * 100), beat) if now - self.first > START else None


class Listener(threading.Thread):
    """Chiama send(bytes) con A;livello;battito;voce finche' c'e' musica."""

    def __init__(self, send, log):
        super().__init__(daemon=True)
        self.send, self.log = send, log

    def run(self):
        try:
            import comtypes
            comtypes.CoInitialize()
            from pycaw.pycaw import AudioUtilities, IAudioMeterInformation
        except Exception as e:
            self.log.info("Musica non disponibile: %s", e)
            return
        singer = VoiceWatcher(self.log)
        singer.start()
        rhythm, meters, refresh, playing = Rhythm(), [], 0.0, False
        while True:
            now = time.monotonic()
            try:
                if now >= refresh:
                    refresh = now + 3
                    meters = []
                    for s in AudioUtilities.GetAllSessions():
                        name = s.Process.name().lower() if s.Process else ""
                        if name and not any(w in name for w in IGNORE):
                            meters.append(s._ctl.QueryInterface(IAudioMeterInformation))
                peak = max((m.GetPeakValue() for m in meters), default=0.0)
            except Exception:  # app chiusa o uscita audio cambiata: si riprova
                meters, peak = [], 0.0
            r = rhythm.feed(peak, now)
            if r:
                self.send(b"A;%d;%d;%d\n" % (*r, singer.voice))
            elif playing:
                self.send(b"A;-1;0;0\n")
            if bool(r) != playing:
                playing = singer.active = bool(r)
                self.log.info("Musica: %s", "si balla" if playing else "finita")
            time.sleep(max(0.005, 1 / RATE - (time.monotonic() - now)))
