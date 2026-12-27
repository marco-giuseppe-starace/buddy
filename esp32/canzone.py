"""Titolo del brano in riproduzione, preso dai controlli multimediali di Windows."""
import asyncio
import re
import threading
import time

EVERY = 2.0
PLAYING = 4
NOISE = re.compile(r"\s*[\[(][^\])]*\b(official|video|audio|lyrics?|testo|visuali[sz]er|remaster(ed)?|4k|hd|hq)\b[^\])]*[\])]", re.I)


def clean(title, artist):
    """'Artista - Titolo' senza etichette da YouTube ne' ripetizioni."""
    title = " ".join((NOISE.sub("", title or "").strip() or title or "").split())
    artist = " ".join(re.sub(r"( - Topic|VEVO)$", "", artist or "").split())
    if not title:
        return ""
    if artist and artist.lower().replace(" ", "") not in title.lower().replace(" ", ""):
        title = f"{artist} - {title}"
    return title[:120]


class SongWatcher(threading.Thread):
    """Chiama send(bytes) con N;titolo (vuoto = niente in riproduzione)."""

    def __init__(self, send, log):
        super().__init__(daemon=True)
        self.send, self.log = send, log

    def run(self):
        try:
            from winrt.windows.media.control import GlobalSystemMediaTransportControlsSessionManager as Manager
            asyncio.run(self.watch(Manager))
        except Exception as e:
            self.log.info("Titolo delle canzoni non disponibile: %s", e)

    async def watch(self, manager):
        last, sent_at = None, 0.0
        while True:
            try:
                song = await self.current(manager)
            except Exception:  # app chiusa durante la lettura
                song = ""
            # Ripetuto ogni tanto: la scheda potrebbe essersi riavviata.
            if song != last or time.monotonic() - sent_at > 6:
                last, sent_at = song, time.monotonic()
                self.send(f"N;{song}\n".encode("utf-8", "replace"))
            await asyncio.sleep(EVERY)

    @staticmethod
    async def current(manager):
        m = await manager.request_async()
        first = m.get_current_session()
        for s in ([first] if first else []) + list(m.get_sessions()):
            if int(s.get_playback_info().playback_status) == PLAYING:
                p = await s.try_get_media_properties_async()
                song = clean(p.title, p.artist)
                if song:
                    return song
        return ""
