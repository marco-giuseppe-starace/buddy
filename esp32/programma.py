"""Riconosce il programma in primo piano, per far recitare Buddy sul tablet.

Al tablet arrivano solo tipo e nome (W;tipo;attivo;nome): il titolo della finestra serve soltanto qui, per capire
se nel browser c'e' un sito noto, e non viene ne' inviato ne' registrato. Dei tasti si sa solo *quando*, mai quali.
"""
import ctypes
import re
import threading
import time
import unicodedata
import winreg
from ctypes import wintypes
from pathlib import Path

import psutil

(ALTRO, WEB, GIOCO, CODICE, SCRITTURA, CONTI, SLIDE, CHAT, POSTA, VIDEO, GRAFICA, FILE, TERMINALE, STRUMENTI,
 CHIAMATA, IA, NEGOZIO, MUSICA) = range(18)

BROWSER = {"chrome": "Google Chrome", "msedge": "Edge", "firefox": "Firefox", "brave": "Brave", "opera": "Opera",
           "vivaldi": "Vivaldi", "arc": "Arc"}
KNOWN = {
    "code": (CODICE, "VS Code"), "cursor": (CODICE, "Cursor"), "devenv": (CODICE, "Visual Studio"),
    "antigravity": (CODICE, "Antigravity"), "studio64": (CODICE, "Android Studio"), "idea64": (CODICE, "IntelliJ"),
    "pycharm64": (CODICE, "PyCharm"), "sublime_text": (CODICE, "Sublime Text"), "notepad++": (CODICE, "Notepad++"),
    "qtcreator": (CODICE, "Qt Creator"), "dbeaver": (CODICE, "DBeaver"), "arduino ide": (CODICE, "Arduino"),
    "devtoys.app": (CODICE, "DevToys"), "autohotkeyux": (CODICE, "AutoHotkey"),
    "winword": (SCRITTURA, "Word"), "notepad": (SCRITTURA, "Blocco note"), "onenote": (SCRITTURA, "OneNote"),
    "microsoft.notes": (SCRITTURA, "Note"), "obsidian": (SCRITTURA, "Obsidian"), "notion": (SCRITTURA, "Notion"),
    "acrobat": (SCRITTURA, "Acrobat"), "soffice.bin": (SCRITTURA, "LibreOffice"),
    "excel": (CONTI, "Excel"), "calculatorapp": (CONTI, "Calcolatrice"), "msaccess": (CONTI, "Access"),
    "powerpnt": (SLIDE, "PowerPoint"),
    "whatsapp": (CHAT, "WhatsApp"), "whatsapp.root": (CHAT, "WhatsApp"), "telegram": (CHAT, "Telegram"),
    "discord": (CHAT, "Discord"), "slack": (CHAT, "Slack"), "phoneexperiencehost": (CHAT, "Collegamento al telefono"),
    "outlook": (POSTA, "Outlook"), "olk": (POSTA, "Outlook"), "thunderbird": (POSTA, "Thunderbird"),
    "vlc": (VIDEO, "VLC"), "video.ui": (VIDEO, "Film e TV"), "microsoft.media.player": (VIDEO, "Media Player"),
    "netflix": (VIDEO, "Netflix"), "obs64": (VIDEO, "OBS"), "mpc-hc64": (VIDEO, "MPC"),
    "blender": (GRAFICA, "Blender"), "photoshop": (GRAFICA, "Photoshop"), "illustrator": (GRAFICA, "Illustrator"),
    "mspaint": (GRAFICA, "Paint"), "gimp": (GRAFICA, "GIMP"), "figma": (GRAFICA, "Figma"), "photos": (GRAFICA, "Foto"),
    "sharex": (GRAFICA, "ShareX"), "snippingtool": (GRAFICA, "Cattura schermo"), "krita": (GRAFICA, "Krita"),
    "inkscape": (GRAFICA, "Inkscape"), "unity": (GRAFICA, "Unity"), "unrealeditor": (GRAFICA, "Unreal Engine"),
    "explorer": (FILE, "Esplora file"), "7zfm": (FILE, "7-Zip"), "winrar": (FILE, "WinRAR"),
    "cyberduck": (FILE, "Cyberduck"), "coreftp": (FILE, "Core FTP"), "filezilla": (FILE, "FileZilla"),
    "windowsterminal": (TERMINALE, "Terminale"), "cmd": (TERMINALE, "Prompt"), "powershell": (TERMINALE, "PowerShell"),
    "pwsh": (TERMINALE, "PowerShell"), "conhost": (TERMINALE, "Terminale"), "openconsole": (TERMINALE, "Terminale"),
    "wsl": (TERMINALE, "Linux"), "putty": (TERMINALE, "PuTTY"), "mintty": (TERMINALE, "Git Bash"),
    "systemsettings": (STRUMENTI, "Impostazioni"), "taskmgr": (STRUMENTI, "Gestione attivita"),
    "radeonsoftware": (STRUMENTI, "AMD Radeon"), "hwinfo64": (STRUMENTI, "HWiNFO"), "mmc": (STRUMENTI, "Gestione PC"),
    "regedit": (STRUMENTI, "Registro"), "control": (STRUMENTI, "Pannello di controllo"),
    "logioptionsplus": (STRUMENTI, "Logi Options"), "qflipper": (STRUMENTI, "qFlipper"),
    "docker desktop": (STRUMENTI, "Docker"), "zadig-2.9": (STRUMENTI, "Zadig"), "tegrarcmgui": (STRUMENTI, "TegraRcm"),
    "ms-teams": (CHIAMATA, "Teams"), "teams": (CHIAMATA, "Teams"), "zoom": (CHIAMATA, "Zoom"),
    "lync": (CHIAMATA, "Skype"), "skype": (CHIAMATA, "Skype"),
    "claude": (IA, "Claude"), "chatgpt": (IA, "ChatGPT"), "chatgpt classic": (IA, "ChatGPT"),
    "lm studio": (IA, "LM Studio"), "ollama app": (IA, "Ollama"), "codex": (IA, "Codex"),
    "steam": (NEGOZIO, "Steam"), "steamwebhelper": (NEGOZIO, "Steam"), "epicgameslauncher": (NEGOZIO, "Epic Games"),
    "xboxpcapp": (NEGOZIO, "Xbox"), "gamejoltclient": (NEGOZIO, "Game Jolt"), "battle.net": (NEGOZIO, "Battle.net"),
    "winstore.app": (NEGOZIO, "Microsoft Store"), "riotclientux": (NEGOZIO, "Riot"),
    "spotify": (MUSICA, "Spotify"), "itunes": (MUSICA, "iTunes"), "applemusic": (MUSICA, "Apple Music"),
    "robloxstudiobeta": (CODICE, "Roblox Studio"), "robloxstudio": (CODICE, "Roblox Studio"),
    "robloxplayerbeta": (GIOCO, "Roblox"), "hd-player": (GIOCO, "BlueStacks"), "crosvm": (GIOCO, "Google Play Games"),
    "fortniteclient-win64-shipping": (GIOCO, "Fortnite"), "minecraft.windows": (GIOCO, "Minecraft"),
    "leagueclientux": (GIOCO, "League of Legends"),
}
# Siti riconosciuti dal titolo della scheda; conta come parola intera.
SITES = [("youtube music", MUSICA, "YouTube Music"), ("youtube", VIDEO, "YouTube"), ("netflix", VIDEO, "Netflix"),
         ("twitch", VIDEO, "Twitch"), ("prime video", VIDEO, "Prime Video"), ("disney+", VIDEO, "Disney+"),
         ("raiplay", VIDEO, "RaiPlay"), ("spotify", MUSICA, "Spotify"), ("suno", MUSICA, "Suno"),
         ("whatsapp", CHAT, "WhatsApp"), ("telegram", CHAT, "Telegram"), ("discord", CHAT, "Discord"),
         ("gmail", POSTA, "Gmail"), ("outlook", POSTA, "Outlook"), ("google meet", CHIAMATA, "Google Meet"),
         ("chatgpt", IA, "ChatGPT"), ("claude", IA, "Claude"), ("gemini", IA, "Gemini"),
         ("github", CODICE, "GitHub"), ("fogli google", CONTI, "Fogli Google"), ("google sheets", CONTI, "Fogli Google"),
         ("documenti google", SCRITTURA, "Documenti Google"), ("google docs", SCRITTURA, "Documenti Google"),
         ("presentazioni google", SLIDE, "Presentazioni Google"), ("canva", GRAFICA, "Canva"), ("figma", GRAFICA, "Figma")]
KEEP = {"startmenuexperiencehost", "searchhost", "shellexperiencehost", "shellhost", "textinputhost", "lockapp",
        "applicationframehost", "consent", "credentialuibroker", "widgetboard"}  # passaggi brevi: resta quello di prima
GAME_DIRS = re.compile(r"\\(?:steamapps\\common|epic games|xboxgames|riot games|gog galaxy\\games|gog games|ea games|"
                       r"origin games|ubisoft game launcher\\games)\\([^\\]+)\\", re.I)
NOT_GAMES = {"launcher", "directxredist", "steamworks shared", "epic online services"}
GAME_CLASSES = {"UnityWndClass", "UnrealWindow", "Valve001", "GLFW30", "LWJGL", "SDL_app", "YYGameMakerYY", "Engine"}

user32 = ctypes.WinDLL("user32")
kernel32 = ctypes.WinDLL("kernel32")
version = ctypes.WinDLL("version")
user32.GetForegroundWindow.restype = wintypes.HWND
ENUM = ctypes.WINFUNCTYPE(wintypes.BOOL, wintypes.HWND, wintypes.LPARAM)
user32.EnumChildWindows.argtypes = [wintypes.HWND, ENUM, wintypes.LPARAM]
for fn in (user32.GetWindowTextW, user32.GetClassNameW):
    fn.argtypes = [wintypes.HWND, wintypes.LPWSTR, ctypes.c_int]
user32.GetWindowThreadProcessId.argtypes = [wintypes.HWND, ctypes.POINTER(wintypes.DWORD)]


class LastInput(ctypes.Structure):
    _fields_ = [("size", wintypes.UINT), ("time", wintypes.DWORD)]


def idle_seconds():
    info = LastInput(ctypes.sizeof(LastInput), 0)
    user32.GetLastInputInfo(ctypes.byref(info))
    return ((kernel32.GetTickCount() - info.time) & 0xFFFFFFFF) / 1000


def text(fn, hwnd):
    buf = ctypes.create_unicode_buffer(512)
    fn(hwnd, buf, 512)
    return buf.value


def pid_of(hwnd):
    pid = wintypes.DWORD()
    user32.GetWindowThreadProcessId(hwnd, ctypes.byref(pid))
    return pid.value


def description(path):
    """Nome del programma scritto dentro il suo file .exe."""
    try:
        size = version.GetFileVersionInfoSizeW(path, None)
        data = ctypes.create_string_buffer(size)
        if not size or not version.GetFileVersionInfoW(path, 0, size, data):
            return ""
        ptr, n = ctypes.c_void_p(), wintypes.UINT()
        if not version.VerQueryValueW(data, r"\VarFileInfo\Translation", ctypes.byref(ptr), ctypes.byref(n)) or not n.value:
            return ""
        lang, page = ctypes.cast(ptr, ctypes.POINTER(wintypes.WORD * 2)).contents
        for key in ("FileDescription", "ProductName"):
            if version.VerQueryValueW(data, rf"\StringFileInfo\{lang:04x}{page:04x}\{key}", ctypes.byref(ptr), ctypes.byref(n)) and n.value:
                s = ctypes.wstring_at(ptr, n.value).strip("\0 ").strip()
                if s:
                    return s
    except OSError:
        pass
    return ""


_games = {"at": 0.0, "set": set()}


def windows_games():
    """Programmi che Windows stesso ha riconosciuto come giochi."""
    if time.monotonic() - _games["at"] > 60 or not _games["at"]:
        found = set()
        try:
            with winreg.OpenKey(winreg.HKEY_CURRENT_USER, r"System\GameConfigStore\Children") as root:
                for i in range(winreg.QueryInfoKey(root)[0]):
                    try:
                        with winreg.OpenKey(root, winreg.EnumKey(root, i)) as k:
                            found.add(winreg.QueryValueEx(k, "MatchedExeFullPath")[0].lower())
                    except OSError:
                        pass
        except OSError:
            pass
        _games.update(at=time.monotonic(), set=found)
    return _games["set"]


def tidy(name):
    name = re.sub(r"[™®©]", "", name)
    name = unicodedata.normalize("NFKD", name).encode("ascii", "ignore").decode()
    name = re.sub(r"[-_ ]*(win(64|32)|shipping|x64|x86)\b", "", name.replace(";", " "), flags=re.I)
    name = re.sub(r"\s+", " ", name).strip()[:40]
    return name.title() if name.islower() else name


def classify(stem, path, title="", cls="", games=()):
    """(tipo, nome) di un programma; tutto in minuscolo tranne path e title."""
    stem = stem.lower()
    if stem in BROWSER:
        low = title.lower()
        for word, kind, name in SITES:
            if re.search(rf"(?<!\w){re.escape(word)}(?!\w)", low):
                return kind, name
        return WEB, BROWSER[stem]
    if stem in KNOWN:
        return KNOWN[stem]
    if stem in ("javaw", "java") and title.startswith("Minecraft"):
        return GIOCO, "Minecraft"
    m = GAME_DIRS.search(path)
    if m and m[1].lower() not in NOT_GAMES:
        return GIOCO, tidy(m[1])
    name = tidy(description(path) if path else "") or tidy(stem.capitalize())
    if path.lower() in games or cls in GAME_CLASSES:
        return GIOCO, name
    return ALTRO, name


def foreground():
    """None = scrivania o niente; "tieni" = finestra di passaggio; altrimenti (tipo, nome)."""
    hwnd = user32.GetForegroundWindow()
    if not hwnd:
        return "tieni"
    cls = text(user32.GetClassNameW, hwnd)
    if cls in ("Progman", "WorkerW"):
        return None
    if cls in ("Shell_TrayWnd", "XamlExplorerHostIslandWindow", "ForegroundStaging", "MultitaskingViewFrame"):
        return "tieni"
    pid = pid_of(hwnd)
    if cls == "ApplicationFrameWindow":  # app dello Store: il programma vero e' in una finestra interna
        inner = []

        def look(h, _):
            if pid_of(h) != pid:
                inner.append(pid_of(h))
            return not inner
        user32.EnumChildWindows(hwnd, ENUM(look), 0)
        pid = inner[0] if inner else pid
    try:
        proc = psutil.Process(pid)
        exe = proc.name()
        try:
            path = proc.exe()
        except psutil.Error:
            path = ""
    except psutil.Error:
        return "tieni"
    stem = exe[:-4] if exe.lower().endswith(".exe") else exe
    if stem.lower() in KEEP:
        return "tieni"
    return classify(stem, path, text(user32.GetWindowTextW, hwnd), cls, windows_games())


class AppWatcher(threading.Thread):
    """Ogni secondo chiama send(bytes) con W;tipo;attivo;nome (tipo -1 = scrivania)."""

    def __init__(self, send, log):
        super().__init__(daemon=True)
        self.send, self.log = send, log

    def run(self):
        now, candidate, failed = None, None, False
        while True:
            try:
                seen = foreground()
                if seen != "tieni":
                    # Deve restare in primo piano per due letture: passare da una finestra all'altra non conta.
                    if seen == candidate:
                        now = seen
                    candidate = seen
                idle = idle_seconds()
                active = 2 if idle < 1.5 else 1 if idle < 180 else 0
                kind, name = now or (-1, "")
                self.send(f"W;{kind};{active};{name}\n".encode("ascii", "replace"))
                failed = False
            except Exception:
                if not failed:
                    self.log.exception("Programma in primo piano non leggibile")
                failed = True
            time.sleep(0.7)
