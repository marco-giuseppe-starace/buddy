// Pagina "Buddy": parla con l'app desktop di Claude (protocollo Hardware Buddy, BLE).
#include "claude.h"
#include "ble_bridge.h"
#include <ArduinoJson.h>
#include <Preferences.h>
#include <TFT_eSPI.h>
#include <esp_mac.h>

extern TFT_eSPI tft;
constexpr uint16_t BG = TFT_BLACK, CARD = 0x18E3, MUTED = 0x9CF3;
constexpr uint32_t LIVE_MS = 30000;
constexpr uint32_t GUARD_MS = 800;  // evita di approvare per sbaglio appena appare la richiesta
constexpr int MAX_ENTRIES = 2;

static Preferences prefs;
static int total, running, waitingN;
static uint32_t tokensToday, appr, denied;
static String entries[MAX_ENTRIES], msg, promptId, promptTool, promptHint, answered, devName;
static uint32_t lastLive, promptSince, moodUntil;
static uint8_t mood = M_IDLE;
static int64_t clockBase = -1;
static uint32_t clockAt;
static bool isOpen, dirty;
// Sessioni di Claude Code (VS Code), via USB da pc_monitor.py
static int vTotal, vRun, vWait, vDone = -1;
static char vTool[24];
static uint32_t vLast, vWaitSince;

// I font del display sono solo ASCII: toglie gli accenti e sostituisce il resto.
static String ascii(const char *s) {
  static const char MAP[] = "AAAAAAACEEEEIIIIDNOOOOOxOUUUUYTsaaaaaaaceeeeiiiidnooooo/ouuuuyty";
  String o;
  while (s && *s) {
    uint8_t c = *s++;
    uint32_t u = c;
    int extra = c >= 0xF0 ? 3 : c >= 0xE0 ? 2 : c >= 0xC0 ? 1 : 0;
    if (extra) u = c & (0x3F >> extra);
    while (extra-- && (*s & 0xC0) == 0x80) u = u << 6 | (*s++ & 0x3F);
    if (u >= 32 && u < 127) o += (char)u;
    else if (u < 32) o += ' ';
    else if (u >= 0xC0 && u <= 0xFF) o += MAP[u - 0xC0];
    else if (u == 0x2018 || u == 0x2019) o += '\'';
    else if (u == 0x201C || u == 0x201D) o += '"';
    else if (u == 0x2013 || u == 0x2014) o += '-';
    else if (u == 0x2026) o += "...";
    else o += '?';
  }
  return o;
}

static bool sendJson(JsonDocument &d) {
  String s;
  serializeJson(d, s);
  s += '\n';
  Serial.print(s);
  return bleWrite((const uint8_t *)s.c_str(), s.length()) == s.length();
}

static void setMood(uint8_t m, uint32_t ms) { mood = m; moodUntil = millis() + ms; }

bool claudeLive() { return lastLive && millis() - lastLive < LIVE_MS; }
// Reazioni al PC: una condizione deve durare un po' per accendersi e per spegnersi.
struct Trigger {
  bool on; uint32_t since;
  void feed(bool cond, uint32_t now) {
    if (cond == on) since = now;
    else if (now - since > (on ? 4000 : 2500)) { on = cond; since = now; }
  }
};
static Trigger tHot, tRam, tGame, tCpu, tDown;
static uint32_t pcLast, forceUntil, anticUntil, nextAntic = 6000;
static int pcMood = -1, pcHour = -1, forced;
static uint8_t antic;

void pcData(float cpu, float cpuT, float gpu, float gpuT, float ramPct, float downMB, int hour) {
  uint32_t now = millis();
  if (!pcLast) tHot = tRam = tGame = tCpu = tDown = {false, now};
  pcLast = now;
  pcHour = hour;
  // Soglie un po' piu' basse per spegnersi, cosi' non va avanti e indietro.
  tHot.feed(max(cpuT, gpuT) >= (tHot.on ? 80 : 85), now);
  tRam.feed(ramPct >= (tRam.on ? 87 : 90), now);
  tGame.feed(gpu >= (tGame.on ? 45 : 60), now);
  tCpu.feed(cpu >= (tCpu.on ? 65 : 80), now);
  tDown.feed(downMB >= (tDown.on ? 3 : 5), now);
}

static void pcUpdate() {
  if (pcLast && millis() - pcLast > 6000) {  // monitor chiuso
    pcLast = 0;
    pcHour = -1;
  }
  int m = !pcLast ? -1 : tHot.on ? M_HOT : tRam.on ? M_SPIRAL : tGame.on ? M_COOL
          : tCpu.on ? M_TURBO : tDown.on ? M_DOWN : -1;
  if (m == pcMood) return;
  pcMood = m;
  dirty = true;
  Serial.printf("MOOD;%d\n", m);
}

bool danceVoice = false;
float danceLevel = 0;
uint32_t danceBeat = 0, danceCount = 0;
static uint32_t musicLast;
static bool wasDancing;
static bool dancing() { return musicLast && millis() - musicLast < 1500; }

static bool scene;  // false = Buddy, true = gara di auto
bool raceMusic() { return dancing(); }
void sceneForce(int shot) {
  scene = shot >= 0;
  raceForce(shot);
  Serial.printf("SCENE;%d;%.1f fps\n", scene, raceFps());
}

void musicLine(const char *s) {
  int level, beat, voice = 0;
  if (sscanf(s, "A;%d;%d;%d", &level, &beat, &voice) < 2) return;
  danceVoice = voice > 0;
  if (level < 0) { musicLast = 0; return; }
  musicLast = millis();
  danceLevel = constrain(level, 0, 100) / 100.0f;
  if (beat) { danceBeat = musicLast; danceCount++; }
}

static uint32_t vTokens;

void tokenLine(const char *s) {
  uint32_t n = strtoul(s + 2, nullptr, 10);
  if (n / 100 != vTokens / 100) dirty = true;
  vTokens = n;
}

// L'app conta solo le proprie sessioni; il massimo evita di contarne qualcuna due volte.
static String tokenText() {
  uint32_t n = max(tokensToday, vTokens);
  if (n < 1000) return String(n);
  if (n < 1000000) return String(n / 1000.0f, n < 10000 ? 1 : 0) + "k";
  return String(n / 1000000.0f, 1) + "M";
}

static String song;
static int songW;
static uint32_t songAt;
static bool songShown;

void songLine(const char *s) {
  String n = ascii(s + 2);
  if (n == song) return;
  song = n;
  songW = tft.textWidth(song, 2);
  songAt = millis();
  dirty = true;
}

// Titolo del brano: fermo se ci sta, altrimenti scorre in tondo.
static void drawSong() {
  static TFT_eSprite bar(&tft);
  if (!bar.created()) {
    bar.setColorDepth(1);
    bar.createSprite(308, 16);
    bar.setBitmapColor(TFT_WHITE, BG);
    bar.setTextColor(TFT_WHITE);
    bar.setTextWrap(false);
  }
  bar.fillSprite(0);
  int loop = songW + 40, x = 0;
  uint32_t t = millis() - songAt;
  if (songW > 308 && t > 2000) x = (t - 2000) / 25 % loop;
  bar.drawString(song, -x, 0, 2);
  if (songW > 308) bar.drawString(song, loop - x, 0, 2);
  bar.pushSprite(6, 204);
}

void barShot() {
  uint16_t row[320];
  Serial.println("BAR;320;58");
  for (int y = 182; y < 240; y++) {
    tft.readRect(0, y, 320, 1, row);
    Serial.write((uint8_t *)row, sizeof(row));
  }
}

static const char *pcPhrase() {
  if (dancing() && pcMood != M_HOT && pcMood != M_SPIRAL && pcMood != M_COOL) return "Adoro questa canzone!";
  switch (pcMood) {
    case M_HOT: return "Che caldo qui dentro!";
    case M_SPIRAL: return "RAM piena, mi gira la testa";
    case M_COOL: return "Si gioca!";
    case M_TURBO: return "CPU a tutta!";
    case M_DOWN: return "Gnam, download!";
  }
  return nullptr;
}

void claudeForce(int m) {
  if (m < 0 || m >= M_COUNT) return;
  forced = m;
  forceUntil = millis() + 5000;
}

// Ogni tanto, quando e' tranquillo, fa qualcosa da solo. Di notte sbadiglia.
static uint8_t idleMood(uint32_t now) {
  if (now < anticUntil) return antic;
  if (now > nextAntic) {
    static const uint8_t A[] = {M_WINK, M_SUSPECT, M_SURPRISE, M_GIGGLE};
    bool night = pcHour >= 0 && pcHour < 6;
    antic = night && random(3) ? M_YAWN : A[random(4)];
    anticUntil = now + (antic == M_WINK ? 700 : antic == M_SURPRISE ? 1300 : 2500);
    nextAntic = anticUntil + random(6000, 16000);
  }
  return M_IDLE;
}

static bool vsLive() { return vLast && millis() - vLast < 6000; }
static bool anyLive() { return claudeLive() || (vsLive() && vTotal > 0); }
static int allRun() { return running + vRun; }
static int allWait() { return waitingN + vWait; }
uint32_t claudeUrgent() {
  return blePasskey() ? blePasskey() : promptId.length() ? promptSince | 1 : vWait ? vWaitSince | 1 : 0;
}

void vscodeLine(const char *s) {
  int t, r, w, d, n = 0;
  if (sscanf(s, "V;%d;%d;%d;%d;%n", &t, &r, &w, &d, &n) != 4 || !n) return;
  if (vDone >= 0 && d > vDone) setMood(M_CELEBRATE, 4000);
  if (w > vWait) vWaitSince = millis();
  if (t != vTotal || r != vRun || w != vWait || strncmp(vTool, s + n, sizeof(vTool) - 1)) dirty = true;
  vTotal = t; vRun = r; vWait = w; vDone = d;
  strlcpy(vTool, s + n, sizeof(vTool));
  vLast = millis();
}

static void command(const char *cmd, JsonDocument &d) {
  if (!strcmp(cmd, "char_begin")) return;  // niente file: senza risposta l'app rinuncia
  JsonDocument r;
  r["ack"] = cmd;
  r["ok"] = true;
  if (!strcmp(cmd, "status")) {
    JsonObject o = r["data"].to<JsonObject>();
    o["name"] = devName;
    o["sec"] = bleSecure();
    o["sys"]["up"] = millis() / 1000;
    o["sys"]["heap"] = ESP.getFreeHeap();
    o["stats"]["appr"] = appr;
    o["stats"]["deny"] = denied;
  } else if (!strcmp(cmd, "name")) {
    devName = ascii(d["name"] | "Claude");
    prefs.putString("name", devName);
  } else if (!strcmp(cmd, "unpair")) {
    sendJson(r);
    bleClearBonds();
    return;
  } else if (strcmp(cmd, "owner")) {
    r["ok"] = false;
    r["error"] = "unsupported";
  }
  sendJson(r);
}

void claudeLine(const char *text) {
  JsonDocument d;
  if (deserializeJson(d, text)) return;
  lastLive = millis();
  if (d["cmd"].is<const char *>()) { command(d["cmd"], d); return; }
  if (d["time"].is<JsonArray>()) {
    clockBase = d["time"][0].as<int64_t>() + d["time"][1].as<int32_t>();
    clockAt = millis();
    return;
  }
  if (d["evt"].is<const char *>()) {
    if (d["evt"] == "turn") setMood(M_CELEBRATE, 4000);
    return;
  }
  if (!d["total"].is<int>()) return;

  total = d["total"];
  running = d["running"] | 0;
  waitingN = d["waiting"] | 0;
  tokensToday = d["tokens_today"] | tokensToday;
  msg = ascii(d["msg"] | "");
  JsonArray a = d["entries"];
  for (int i = 0; i < MAX_ENTRIES; i++) entries[i] = ascii(a[i] | "");
  String id = d["prompt"]["id"] | "";
  if (id.length() && id == answered) id = "";
  if (id != promptId) {
    promptId = id;
    promptSince = millis();
  }
  promptTool = ascii(d["prompt"]["tool"] | "");
  promptHint = ascii(d["prompt"]["hint"] | "");
  dirty = true;
}

void claudePoll() {
  pcUpdate();
  if (dancing() != wasDancing) {
    wasDancing = !wasDancing;
    dirty = true;
    Serial.printf("DANCE;%d\n", wasDancing);
  }
  static char buf[5120];
  static size_t len = 0;
  static bool over = false;
  while (bleAvailable()) {
    char c = bleRead();
    if (c == '\n') {
      buf[len] = 0;
      if (!over && len) claudeLine(buf);
      len = 0;
      over = false;
    } else if (len < sizeof(buf) - 1) buf[len++] = c;
    else over = true;
  }
  if (vLast && !vsLive()) {  // monitor chiuso: dati non piu' validi
    vLast = 0;
    vTotal = vRun = vWait = 0;
    vDone = -1;
    vTool[0] = 0;
    dirty = true;
  }
  static bool was = false;
  bool live = claudeLive();
  if (was && !live) {  // mai lasciare a schermo una richiesta scaduta
    promptId = "";
    total = running = waitingN = 0;
    for (auto &e : entries) e = "";
  }
  if (was != live) dirty = true;
  was = live;
}

void claudeInit() {
  prefs.begin("buddy");
  appr = prefs.getUInt("appr");
  denied = prefs.getUInt("deny");
  scene = prefs.getUChar("scene");
  uint8_t mac[6];
  esp_read_mac(mac, ESP_MAC_BT);
  char n[16];
  snprintf(n, sizeof(n), "Claude-%02X%02X", mac[4], mac[5]);
  devName = prefs.getString("name", n);
  bleInit(n);
}

// Scrive a capo dentro la larghezza w; true se il testo ci sta tutto.
static bool wrapped(const String &s, int x, int y, int w, int rows) {
  unsigned p = 0;
  for (int r = 0; r < rows && p < s.length(); r++) {
    unsigned n = 1;
    while (p + n < s.length() && tft.textWidth(s.substring(p, p + n + 1), 2) <= w) n++;
    tft.drawString(s.substring(p, p + n), x, y + r * 17, 2);
    p += n;
  }
  return p >= s.length();
}

static void header() {
  tft.fillRect(0, 0, 320, 22, BG);
  tft.setTextDatum(TL_DATUM);
  tft.setTextColor(TFT_CYAN, BG);
  tft.drawString("Tocca: menu", 6, 4, 2);
  tft.setTextDatum(TC_DATUM);
  tft.setTextColor(TFT_WHITE, BG);
  tft.drawString("Claude Buddy", 160, 4, 2);
  if (clockBase >= 0) {
    uint32_t m = (clockBase + (millis() - clockAt) / 1000) / 60 % 1440;
    char t[8];
    snprintf(t, sizeof(t), "%02u:%02u", (unsigned)(m / 60), (unsigned)(m % 60));
    tft.setTextDatum(TR_DATUM);
    tft.drawString(t, 314, 4, 2);
  }
}

static bool widePrompt() { return promptId.length() && promptHint.length() > 140; }

static void drawPrompt() {
  bool wide = widePrompt();
  int y = wide ? 26 : 88;
  tft.setTextDatum(TL_DATUM);
  tft.setTextColor(TFT_ORANGE, BG);
  int x = 6 + tft.drawString("Claude chiede: ", 6, y, 2);
  tft.setTextColor(TFT_WHITE, BG);
  bool all = wrapped(promptTool, x, y, 314 - x, 1);
  tft.setTextColor(TFT_YELLOW, BG);
  all &= wrapped(promptHint, 6, y + 19, 308, wide ? 6 : 4);
  if (!all) {
    tft.fillRect(0, 158, 320, 20, BG);
    tft.setTextColor(TFT_RED, BG);
    tft.drawString("Testo tagliato: controlla sul PC", 6, 160, 2);
  }
  tft.fillRoundRect(5, 180, 150, 56, 8, 0x8000);
  tft.fillRoundRect(165, 180, 150, 56, 8, 0x0320);
  tft.setTextDatum(MC_DATUM);
  tft.setTextColor(TFT_WHITE, 0x8000);
  tft.drawString("NEGA", 80, 208, 4);
  tft.setTextColor(TFT_WHITE, 0x0320);
  tft.drawString("APPROVA", 240, 208, 4);
}

static void drawStatus() {
  bool live = anyLive();
  const char *t = !live ? (bleConnected() ? "Collegato" : "Non collegato")
                  : allWait() ? "In attesa di te" : allRun() ? "Al lavoro..." : "Tranquillo";
  tft.setTextDatum(TL_DATUM);
  tft.setTextColor(!live ? MUTED : allWait() ? TFT_ORANGE : allRun() ? TFT_GREEN : TFT_CYAN, BG);
  if (pcPhrase() && !allWait()) {
    tft.setTextColor(TFT_YELLOW, BG);
    t = pcPhrase();
  }
  tft.drawString(t, 6, 185, 2);
  songShown = dancing() && song.length() && !allWait();
  if (!live) {
    tft.setTextColor(MUTED, BG);
    if (!songShown) tft.drawString("Developer > Open Hardware Buddy", 6, 204, 2);
    tft.drawString("Nome Bluetooth: " + devName, 6, 222, 2);
    return;
  }
  tft.setTextDatum(TR_DATUM);
  tft.setTextColor(MUTED, BG);
  tft.drawString(String(total + vTotal) + (total + vTotal == 1 ? " sessione  " : " sessioni  ") +
                 tokenText() + " token", 314, 185, 2);
  tft.setTextDatum(TL_DATUM);
  tft.setTextColor(TFT_WHITE, BG);
  String first = entries[0].length() ? entries[0] : msg, second = entries[1];
  if (vRun || vWait) {
    second = first;
    first = String(vWait ? "VS Code chiede: " : "VS Code: ") + (vTool[0] ? vTool : vWait ? "permesso" : "sto pensando");
  }
  if (songShown) second = first;  // la prima riga e' per il titolo
  else wrapped(first, 6, 204, 308, 1);
  tft.setTextColor(MUTED, BG);
  wrapped(second, 6, 222, 308, 1);
}

static void drawPasskey(uint32_t k) {
  char t[8];
  snprintf(t, sizeof(t), "%06lu", (unsigned long)k);
  tft.setTextDatum(MC_DATUM);
  tft.setTextColor(TFT_WHITE, BG);
  tft.drawString("Scrivi questo codice sul PC", 160, 70, 2);
  tft.setTextColor(TFT_CYAN, BG);
  tft.setTextSize(2);
  tft.drawString(t, 160, 125, 4);
  tft.setTextSize(1);
}

void claudeOpen() { faceOpen(); isOpen = dirty = true; }
void claudeClose() { faceClose(); isOpen = false; }

void claudeDraw() {
  static uint32_t frame = 0, shownKey = 0, minute = 0;
  static bool wasConn = false;
  if (!isOpen) return;
  uint32_t now = millis(), key = blePasskey();
  bool conn = bleConnected();
  if (key != shownKey || conn != wasConn || now / 30000 != minute) dirty = true;
  shownKey = key;
  wasConn = conn;
  minute = now / 30000;
  if (dirty) {
    dirty = false;
    header();
    // La faccia si ridisegna da sola: pulire solo il resto evita lo sfarfallio.
    int top = key || widePrompt() ? 22 : promptId.length() ? 22 + FACE_SMALL_H : 22 + FACE_H;
    tft.fillRect(0, top, 320, 240 - top, BG);
    songShown = false;
    if (key) drawPasskey(key);
    else if (promptId.length()) drawPrompt();
    else drawStatus();
    frame = 0;
  }
  if (key || widePrompt() || (frame && now - frame < 33)) return;
  frame = now;
  if (songShown) drawSong();
  // Se Claude ha bisogno di te torna Buddy, poi la gara riprende da sola.
  if (scene && !promptId.length() && !allWait() && now >= forceUntil) {
    raceDraw(22);
    return;
  }
  int busy = allRun();
  // Mentre Claude lavora le reazioni al PC si alternano; il caldo ha la precedenza.
  bool showPc = pcMood >= 0 && (pcMood == M_HOT || !busy || now % 10000 < 4000);
  bool showDance = dancing() && pcMood != M_SPIRAL && pcMood != M_COOL && (!busy || now % 10000 < 6000);
  uint8_t st = now < forceUntil ? forced
               : promptId.length() ? M_ATTENTION
               : now < moodUntil ? mood
               : allWait()       ? M_ATTENTION
               : pcMood == M_HOT ? M_HOT
               : showDance       ? M_DANCE
               : showPc          ? pcMood
               : !anyLive()      ? M_SLEEP
               : busy            ? M_BUSY : idleMood(now);
  faceDraw(st, 22, promptId.length() > 0);
}

void claudeTap(int x, int y) {
  if (blePasskey()) return;
  if (promptId.length()) {
    if (y < 176 || (x > 155 && x < 165) || millis() - promptSince < GUARD_MS) return;
    bool yes = x >= 165;
    JsonDocument d;
    d["cmd"] = "permission";
    d["id"] = promptId;
    d["decision"] = yes ? "once" : "deny";
    if (!sendJson(d)) {  // non consegnato: la richiesta resta a schermo
      setMood(M_DIZZY, 2000);
      return;
    }
    answered = promptId;
    promptId = "";
    if (yes) prefs.putUInt("appr", ++appr);
    else prefs.putUInt("deny", ++denied);
    setMood(yes ? M_HEART : M_DIZZY, 2500);
    dirty = true;
    return;
  }
  // Ogni tocco cambia animazione: Buddy, gara, Buddy...
  scene = !scene;
  prefs.putUChar("scene", scene);
  if (!scene) setMood(M_HEART, 1500);  // contento di essere tornato
  Serial.printf("SCENE;%d\n", scene);
}
