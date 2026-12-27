// Monitor PC per ESP32 "Cheap Yellow Display" (ILI9341 320x240).
// Riceve via USB, una riga alla volta:
// S;cpu%;cpuC;gpu%;gpuC;ramGB;ramTotGB;vramGB;vramTotGB;HH:MM;F:nome=rpm;D:voce=valore...
// F = ventole (pagina 1), D = righe della pagina dettagli. 
// Altre righe in arrivo: M;testo (messaggio in basso), T;x;y (tocco simulato, per i test).
// Righe inviate al PC: CMD;nome, P;pagina, TOUCH;x;y;rawx;rawy
// Un valore negativo significa "non disponibile".
#include <Arduino.h>
#include <Preferences.h>
#include <SPI.h>
#include <TFT_eSPI.h>
#include <XPT2046_Touchscreen.h>
#include "claude.h"

TFT_eSPI tft;
TFT_eSprite spr(&tft);
TFT_eSprite fx(&tft);  // animazione del Reattore, 8 bit
SPIClass touchSPI(VSPI);
XPT2046_Touchscreen ts(33, 36);
Preferences prefs;

constexpr uint32_t TIMEOUT_MS = 6000;
constexpr int MAX_FANS = 4;
constexpr int MAX_DETAILS = 18;
constexpr int MAX_FIELDS = 10 + MAX_FANS + MAX_DETAILS;
constexpr int BOOT_BTN = 0;
constexpr uint32_t SCREEN_OFF_MS = 300000;
constexpr uint16_t BG = TFT_BLACK;
constexpr uint16_t CARD = 0x18E3;
constexpr uint16_t MUTED = 0x9CF3;

char line[1024];
char lastLine[1024];

enum Page { HOME, MONITOR, DETAILS, AUDIO, APPS, PC, LIGHT, REACTOR, CONFIRM, BUDDY };
const char *const TITLES[] = {"Menu", "Monitor PC", "Dettagli", "Audio", "App", "Comandi PC", "Luminosita", "Reattore", "Conferma", "Buddy"};
enum Icon { I_SCREEN, I_LIST, I_NOTE, I_GRID, I_POWER, I_SUN, I_LOCK, I_OFF, I_MOON, I_RESTART,
            I_CANCEL, I_PLAY, I_NEXT, I_PREV, I_VUP, I_VDOWN, I_MUTE, I_GLOBE, I_FOLDER, I_CALC,
            I_GEAR, I_CROP, I_ATOM, I_BUDDY };

// go >= 0: apre una pagina. confirm: chiede conferma. light >= 0: luminosita in percento.
struct Button { const char *label; Icon icon; uint16_t color; int go; const char *cmd; bool confirm; int light; };

const Button HOME_B[8] = {
  {"Monitor", I_SCREEN, TFT_GREEN, MONITOR, "", false, -1},
  {"Dettagli", I_LIST, TFT_CYAN, DETAILS, "", false, -1},
  {"Audio", I_NOTE, TFT_MAGENTA, AUDIO, "", false, -1},
  {"App", I_GRID, TFT_ORANGE, APPS, "", false, -1},
  {"PC", I_POWER, TFT_RED, PC, "", false, -1},
  {"Luce", I_SUN, TFT_YELLOW, LIGHT, "", false, -1},
  {"Reattore", I_ATOM, TFT_RED, REACTOR, "", false, -1},
  {"Buddy", I_BUDDY, TFT_ORANGE, BUDDY, "", false, -1}};
const Button AUDIO_B[6] = {
  {"Indietro", I_PREV, TFT_MAGENTA, -1, "prev", false, -1},
  {"Play/Pausa", I_PLAY, TFT_GREEN, -1, "play", false, -1},
  {"Avanti", I_NEXT, TFT_MAGENTA, -1, "next", false, -1},
  {"Volume -", I_VDOWN, TFT_CYAN, -1, "voldown", false, -1},
  {"Muto", I_MUTE, TFT_RED, -1, "mute", false, -1},
  {"Volume +", I_VUP, TFT_CYAN, -1, "volup", false, -1}};
const Button APPS_B[6] = {
  {"Browser", I_GLOBE, TFT_CYAN, -1, "browser", false, -1},
  {"File", I_FOLDER, TFT_YELLOW, -1, "files", false, -1},
  {"Calcolatrice", I_CALC, TFT_GREEN, -1, "calc", false, -1},
  {"Attivita", I_LIST, TFT_ORANGE, -1, "taskmgr", false, -1},
  {"Impostazioni", I_GEAR, TFT_WHITE, -1, "settings", false, -1},
  {"Cattura", I_CROP, TFT_MAGENTA, -1, "snip", false, -1}};
const Button PC_B[6] = {
  {"Blocca", I_LOCK, TFT_YELLOW, -1, "lock", false, -1},
  {"Monitor off", I_OFF, TFT_CYAN, -1, "screenoff", false, -1},
  {"Sospendi", I_MOON, TFT_MAGENTA, -1, "sleep", true, -1},
  {"Riavvia", I_RESTART, TFT_ORANGE, -1, "restart", true, -1},
  {"Spegni", I_POWER, TFT_RED, -1, "shutdown", true, -1},
  {"Annulla", I_CANCEL, TFT_WHITE, -1, "cancel", false, -1}};
const Button LIGHT_B[6] = {
  {"10%", I_SUN, TFT_YELLOW, -1, "", false, 10},
  {"25%", I_SUN, TFT_YELLOW, -1, "", false, 25},
  {"50%", I_SUN, TFT_YELLOW, -1, "", false, 50},
  {"75%", I_SUN, TFT_YELLOW, -1, "", false, 75},
  {"100%", I_SUN, TFT_YELLOW, -1, "", false, 100},
  {"Spento", I_OFF, TFT_WHITE, -1, "", false, 0}};

constexpr int HEADER_H = 42;  // fascia in alto con il pulsante Menu

int page = BUDDY;
int pageBefore = -1;  // pagina a cui tornare dopo una richiesta di Claude
const Button *pending = nullptr;
int brightness = 100;
bool screenOff = false;
bool wasPressed = false;
uint32_t lastPress = 0, lastTouched = 0, toastUntil = 0;

void backlight(int pct) { ledcWrite(0, pct * 255 / 100); }

const Button *buttonsFor(int p) {
  switch (p) {
    case HOME: return HOME_B;
    case AUDIO: return AUDIO_B;
    case APPS: return APPS_B;
    case PC: return PC_B;
    case LIGHT: return LIGHT_B;
  }
  return nullptr;
}
// Il menu principale ha 4 colonne (8 pulsanti), le altre pagine 3 colonne (6 pulsanti).
int pageCols(int p) { return p == HOME ? 4 : 3; }
int buttonCount(int p) { return p == HOME ? 8 : 6; }
int buttonStep(int p) { return p == HOME ? 79 : 105; }
int buttonW(int p) { return p == HOME ? 76 : 100; }

// Ultimi valori ricevuti, usati dall'animazione del Reattore.
float cpuLoad = 0, cpuTemp = -1, gpuLoad = 0, gpuTemp = -1;
float sCpu = 0, sGpu = 0, spin[3] = {0, 0, 0};
uint32_t lastFrame = 0;
constexpr int FX_X = 60, FX_Y = 24, FX_W = 200, FX_H = 196;
size_t lineLen = 0;
bool overflow = false;
bool online = false;
uint32_t lastData = 0, lastActive = 0;
bool autoOff = false;  // schermo spento per inattivita, non dal pulsante

uint16_t levelColor(float pct) {
  if (pct >= 85) return TFT_RED;
  if (pct >= 65) return TFT_ORANGE;
  return TFT_GREEN;
}

void card(int x, int y, const char *title, const String &big,
          const String &side, uint16_t sideColor, float pct) {
  constexpr int W = 154, H = 80;
  spr.createSprite(W, H);
  spr.fillSprite(BG);
  spr.fillRoundRect(0, 0, W, H, 6, CARD);
  spr.setTextColor(MUTED, CARD);
  spr.setTextDatum(TL_DATUM);
  spr.drawString(title, 8, 6, 2);
  spr.setTextColor(TFT_WHITE, CARD);
  spr.drawString(big, 8, 29, 4);
  spr.setTextColor(sideColor, CARD);
  spr.setTextDatum(TR_DATUM);
  spr.drawString(side, W - 8, 6, 2);
  spr.fillRoundRect(8, 62, W - 16, 10, 4, TFT_BLACK);
  int fill = (W - 16) * constrain(pct, 0.0f, 100.0f) / 100;
  if (fill >= 8) spr.fillRoundRect(8, 62, fill, 10, 4, levelColor(pct));
  spr.pushSprite(x, y);
  spr.deleteSprite();
}

String percent(float v) { return v < 0 ? String("--") : String(v, 0) + "%"; }
String temperature(float v) { return v < 0 ? String("-- C") : String(v, 0) + " C"; }

void memoryCard(int x, int y, const char *title, float used, float total) {
  bool ok = used >= 0 && total > 0;
  float pct = ok ? used * 100 / total : -1;
  card(x, y, title, ok ? String(used, 1) + " GB" : String("--"),
       ok ? "su " + String(total, 0) : String(""), MUTED, pct);
}

void fanStrip(char **fans, int count) {
  spr.createSprite(312, 44);
  spr.fillSprite(BG);
  spr.fillRoundRect(0, 0, 312, 44, 6, CARD);
  spr.setTextDatum(TC_DATUM);
  if (count == 0) {
    spr.setTextColor(MUTED, CARD);
    spr.drawString("Ventole non disponibili", 156, 14, 2);
  }
  for (int i = 0; i < count; i++) {
    char *eq = strchr(fans[i], '=');
    if (!eq) continue;
    *eq = 0;
    int cx = 312 * (2 * i + 1) / (2 * count);
    spr.setTextColor(MUTED, CARD);
    spr.drawString(fans[i], cx, 4, 2);
    spr.setTextColor(TFT_CYAN, CARD);
    spr.drawString(String(atoi(eq + 1)) + " rpm", cx, 23, 2);
  }
  spr.pushSprite(4, 192);
  spr.deleteSprite();
}

void details(char **rows, int count) {
  for (int i = 0; i < MAX_DETAILS; i++) {
    spr.createSprite(154, 22);
    spr.fillSprite(BG);
    if (i < count) {
      char *eq = strchr(rows[i], '=');
      if (eq) *eq = 0;
      spr.fillRoundRect(0, 0, 154, 21, 4, CARD);
      spr.setTextDatum(TL_DATUM);
      spr.setTextColor(MUTED, CARD);
      spr.drawString(rows[i], 6, 3, 2);
      spr.setTextDatum(TR_DATUM);
      spr.setTextColor(TFT_WHITE, CARD);
      spr.drawString(eq ? eq + 1 : "", 148, 3, 2);
    }
    spr.pushSprite(i % 2 ? 162 : 4, 24 + (i / 2) * 24);
    spr.deleteSprite();
  }
}

void speaker(int x, int y, uint16_t c) {
  tft.fillRect(x - 16, y - 5, 7, 10, c);
  tft.fillTriangle(x - 12, y, x, y - 13, x, y + 13, c);
}

void icon(Icon i, int x, int y, uint16_t c) {
  switch (i) {
    case I_SCREEN: case I_OFF:
      tft.drawRoundRect(x - 18, y - 14, 36, 24, 3, c);
      tft.drawRoundRect(x - 17, y - 13, 34, 22, 3, c);
      tft.fillRect(x - 8, y + 13, 16, 3, c);
      if (i == I_OFF) tft.drawWideLine(x - 8, y - 9, x + 8, y + 5, 3, c, CARD);
      break;
    case I_LIST:
      for (int k = -1; k <= 1; k++) {
        tft.fillCircle(x - 14, y + k * 11, 3, c);
        tft.fillRect(x - 6, y + k * 11 - 2, 22, 4, c);
      }
      break;
    case I_NOTE:
      tft.fillCircle(x - 9, y + 11, 5, c); tft.fillCircle(x + 9, y + 8, 5, c);
      tft.fillRect(x - 7, y - 13, 3, 24, c); tft.fillRect(x + 11, y - 16, 3, 24, c);
      tft.drawWideLine(x - 6, y - 12, x + 12, y - 15, 5, c, CARD);
      break;
    case I_GRID:
      for (int k = 0; k < 4; k++)
        tft.fillRoundRect(x - 16 + (k % 2) * 18, y - 16 + (k / 2) * 18, 14, 14, 3, c);
      break;
    case I_POWER:
      tft.drawArc(x, y, 16, 12, 215, 145, c, CARD);
      tft.fillRect(x - 2, y - 17, 4, 16, c);
      break;
    case I_SUN:
      tft.fillCircle(x, y, 8, c);
      for (int a = 0; a < 360; a += 45)
        tft.drawWideLine(x + 12 * cosf(a * DEG_TO_RAD), y + 12 * sinf(a * DEG_TO_RAD),
                         x + 17 * cosf(a * DEG_TO_RAD), y + 17 * sinf(a * DEG_TO_RAD), 3, c, CARD);
      break;
    case I_LOCK:
      tft.drawArc(x, y - 5, 10, 7, 90, 270, c, CARD);
      tft.fillRoundRect(x - 14, y - 4, 28, 20, 3, c);
      break;
    case I_MOON:
      tft.fillCircle(x, y, 15, c); tft.fillCircle(x + 7, y - 5, 13, CARD);
      break;
    case I_RESTART:
      tft.drawArc(x, y, 16, 12, 220, 130, c, CARD);
      tft.fillTriangle(x + 6, y + 4, x + 20, y + 4, x + 14, y + 15, c);
      break;
    case I_CANCEL:
      tft.drawWideLine(x - 12, y - 12, x + 12, y + 12, 5, c, CARD);
      tft.drawWideLine(x + 12, y - 12, x - 12, y + 12, 5, c, CARD);
      break;
    case I_PLAY:
      tft.fillTriangle(x - 16, y - 13, x - 16, y + 13, x + 4, y, c);
      tft.fillRect(x + 7, y - 13, 4, 26, c); tft.fillRect(x + 14, y - 13, 4, 26, c);
      break;
    case I_NEXT:
      tft.fillTriangle(x - 12, y - 13, x - 12, y + 13, x + 8, y, c);
      tft.fillRect(x + 9, y - 13, 4, 26, c);
      break;
    case I_PREV:
      tft.fillTriangle(x + 12, y - 13, x + 12, y + 13, x - 8, y, c);
      tft.fillRect(x - 13, y - 13, 4, 26, c);
      break;
    case I_VUP: case I_VDOWN: case I_MUTE:
      speaker(x, y, c);
      if (i == I_MUTE) {
        tft.drawWideLine(x + 6, y - 6, x + 17, y + 6, 3, c, CARD);
        tft.drawWideLine(x + 17, y - 6, x + 6, y + 6, 3, c, CARD);
      } else {
        tft.fillRect(x + 5, y - 2, 14, 4, c);
        if (i == I_VUP) tft.fillRect(x + 10, y - 7, 4, 14, c);
      }
      break;
    case I_GLOBE:
      tft.drawCircle(x, y, 16, c); tft.drawCircle(x, y, 15, c);
      tft.drawEllipse(x, y, 7, 16, c);
      tft.drawFastHLine(x - 15, y, 30, c);
      tft.drawFastHLine(x - 13, y - 8, 26, c); tft.drawFastHLine(x - 13, y + 8, 26, c);
      break;
    case I_FOLDER:
      tft.fillRoundRect(x - 17, y - 14, 15, 10, 3, c);
      tft.fillRoundRect(x - 17, y - 9, 34, 24, 3, c);
      break;
    case I_CALC:
      tft.fillRoundRect(x - 13, y - 17, 26, 34, 3, c);
      tft.fillRect(x - 9, y - 13, 18, 7, CARD);
      for (int k = 0; k < 9; k++)
        tft.fillRect(x - 9 + (k % 3) * 7, y - 2 + (k / 3) * 6, 4, 3, CARD);
      break;
    case I_GEAR:
      for (int a = 0; a < 360; a += 45)
        tft.drawWideLine(x, y, x + 16 * cosf(a * DEG_TO_RAD), y + 16 * sinf(a * DEG_TO_RAD), 5, c, CARD);
      tft.fillCircle(x, y, 11, c); tft.fillCircle(x, y, 5, CARD);
      break;
    case I_ATOM:
      tft.fillCircle(x, y, 5, c);
      tft.drawCircle(x, y, 10, c);
      for (int a = 0; a < 360; a += 90) tft.drawArc(x, y, 18, 14, a + 10, a + 70, c, CARD);
      break;
    case I_BUDDY:
      tft.fillTriangle(x - 15, y - 4, x - 13, y - 18, x - 2, y - 9, c);
      tft.fillTriangle(x + 15, y - 4, x + 13, y - 18, x + 2, y - 9, c);
      tft.fillCircle(x, y + 2, 15, c);
      tft.fillCircle(x - 6, y, 3, CARD); tft.fillCircle(x + 6, y, 3, CARD);
      tft.fillRect(x - 3, y + 8, 6, 2, CARD);
      break;
    case I_CROP:
      tft.fillRect(x - 11, y - 17, 3, 28, c); tft.fillRect(x - 17, y - 11, 28, 3, c);
      tft.fillRect(x + 8, y - 11, 3, 28, c); tft.fillRect(x - 11, y + 8, 28, 3, c);
      break;
  }
}

void drawButton(int i, const Button &b, bool pressed) {
  int c = pageCols(page), w = buttonW(page);
  int x = (c == 4 ? 4 : 5) + (i % c) * buttonStep(page), y = HEADER_H + (i / c) * 90;
  tft.fillRoundRect(x, y, w, 86, 8, CARD);
  tft.drawRoundRect(x, y, w, 86, 8, pressed ? TFT_WHITE : b.color);
  if (pressed) tft.drawRoundRect(x + 1, y + 1, w - 2, 84, 8, TFT_WHITE);
  icon(b.icon, x + w / 2, y + 32, b.color);
  tft.setTextDatum(TC_DATUM);
  tft.setTextColor(TFT_WHITE, CARD);
  tft.drawString(b.label, x + w / 2, y + 64, 2);
}

void drawBack() {
  tft.fillRoundRect(3, 2, 106, 36, 8, 0x0451);
  tft.drawRoundRect(3, 2, 106, 36, 8, TFT_CYAN);
  tft.fillTriangle(12, 20, 24, 11, 24, 29, TFT_WHITE);
  tft.setTextDatum(ML_DATUM);
  tft.setTextColor(TFT_WHITE, 0x0451);
  tft.drawString("Menu", 31, 21, 4);
}

void toast(const char *text) {
  if (!buttonsFor(page)) return;
  tft.fillRect(0, 223, 320, 17, BG);
  tft.setTextDatum(TC_DATUM);
  tft.setTextColor(TFT_YELLOW, BG);
  tft.drawString(text, 160, 223, 2);
  toastUntil = millis() + 4000;
}

void drawConfirm() {
  tft.setTextDatum(MC_DATUM);
  tft.setTextColor(TFT_WHITE, BG);
  tft.drawString(String(pending->label) + " il PC?", 160, 75, 4);
  tft.fillRoundRect(15, 125, 140, 80, 8, 0x0320);
  tft.fillRoundRect(165, 125, 140, 80, 8, 0x8000);
  tft.setTextColor(TFT_WHITE, 0x0320);
  tft.drawString("NO", 85, 165, 4);
  tft.setTextColor(TFT_WHITE, 0x8000);
  tft.drawString("SI", 235, 165, 4);
}

void waiting() {
  tft.setTextDatum(MC_DATUM);
  tft.setTextColor(MUTED, BG);
  tft.drawString("In attesa dei dati dal PC...", 160, 120, 2);
}

// Barra laterale del Reattore: carico in verticale, temperatura sotto.
void sideBar(int x, const char *label, float load, float temp) {
  spr.createSprite(52, FX_H);
  spr.fillSprite(BG);
  spr.setTextDatum(TC_DATUM);
  spr.setTextColor(MUTED, BG);
  spr.drawString(label, 26, 0, 2);
  spr.drawRoundRect(14, 20, 24, 140, 4, MUTED);
  int h = 136 * constrain(load, 0.0f, 100.0f) / 100;
  if (h > 0) spr.fillRect(16, 158 - h, 20, h, levelColor(load));
  spr.setTextColor(TFT_WHITE, BG);
  spr.drawString(percent(load), 26, 164, 2);
  spr.setTextColor(temp < 0 ? MUTED : levelColor(temp), BG);
  spr.drawString(temperature(temp), 26, 180, 2);
  spr.pushSprite(x, FX_Y);
  spr.deleteSprite();
}

// Un fotogramma del Reattore: nucleo che pulsa, anelli che girano col carico,
// scintille sopra il 75%, lampeggio rosso sopra 85 C.
void drawReactor() {
  uint32_t now = millis();
  float dt = min((now - lastFrame) / 1000.0f, 0.2f);
  lastFrame = now;
  if (!fx.created()) return;
  float k = min(1.0f, dt * 3);
  sCpu += (max(cpuLoad, 0.0f) - sCpu) * k;
  sGpu += (max(gpuLoad, 0.0f) - sGpu) * k;
  float hottest = max(cpuTemp, gpuTemp);
  bool hot = hottest >= 85;
  bool flash = hot && (now / 250) % 2;
  uint16_t bg = flash ? 0x6000 : BG;
  uint16_t hc = hottest < 0 ? TFT_CYAN : levelColor(hottest);
  float peak = max(sCpu, sGpu);
  const int cx = FX_W / 2, cy = 88;

  fx.fillSprite(bg);

  spin[0] += dt * (30 + sCpu * 6);
  spin[1] -= dt * (20 + sGpu * 5);
  spin[2] += dt * (10 + (sCpu + sGpu) * 2);
  const int R[3] = {86, 70, 55}, W[3] = {6, 8, 4}, SEG[3] = {12, 8, 6};
  const uint16_t col[3] = {levelColor(cpuTemp), levelColor(gpuTemp), hc};
  for (int r = 0; r < 3; r++) {
    spin[r] = fmodf(spin[r], 360);
    int step = 360 / SEG[r], gap = step / 3;
    for (int s = 0; s < SEG[r]; s++) {
      int a = ((int)spin[r] + s * step) % 360;
      if (a < 0) a += 360;
      fx.drawArc(cx, cy, R[r], R[r] - W[r], a, (a + step - gap) % 360, col[r], bg);
    }
  }

  float pulse = 0.5f + 0.5f * sinf(now * 0.001f * (1.5f + sCpu * 0.06f) * TWO_PI);
  int coreR = 26 + sCpu * 0.12f + pulse * 5;
  for (int g = 4; g >= 1; g--)
    fx.fillCircle(cx, cy, coreR + g * 5, tft.alphaBlend(60 - g * 12 + pulse * 30, hc, bg));
  fx.fillCircle(cx, cy, coreR, hc);
  fx.fillCircle(cx, cy, coreR * 6 / 10, tft.alphaBlend(160, TFT_WHITE, hc));

  if (peak > 75) {
    int n = (peak - 75) / 3;
    for (int i = 0; i < n; i++) {
      float a = random(360) * DEG_TO_RAD, r1 = coreR + 3, r2 = r1 + random(15, 50);
      fx.drawLine(cx + r1 * cosf(a), cy + r1 * sinf(a), cx + r2 * cosf(a), cy + r2 * sinf(a),
                  random(2) ? TFT_YELLOW : TFT_WHITE);
    }
  }

  fx.setTextDatum(MC_DATUM);
  fx.setTextColor(TFT_BLACK);
  fx.drawString(String((int)(sCpu + 0.5f)), cx, cy - 5, 4);
  fx.drawString("CPU %", cx, cy + 14, 2);
  if (hot) {
    fx.setTextColor(flash ? TFT_WHITE : TFT_RED);
    fx.drawString("!! SURRISCALDAMENTO !!", cx, FX_H - 9, 2);
  } else if (peak > 90) {
    fx.setTextColor((now / 200) % 2 ? TFT_YELLOW : TFT_ORANGE);
    fx.drawString("OVERDRIVE", cx, FX_H - 9, 2);
  }
  fx.pushSprite(FX_X, FX_Y);
}

void header(const char *clock) {
  bool compact = page == MONITOR || page == DETAILS || page == REACTOR;
  tft.setTextDatum(TL_DATUM);
  tft.setTextColor(TFT_CYAN, BG);
  if (compact) tft.drawString("Tocca: menu", 6, 4, 2);
  tft.setTextColor(TFT_WHITE, BG);
  tft.setTextDatum(compact ? TC_DATUM : MC_DATUM);
  tft.drawString(TITLES[page], compact || page == HOME ? 160 : 192, compact ? 4 : 20, compact ? 2 : 4);
  tft.setTextDatum(TR_DATUM);
  tft.drawString(clock, 314, compact ? 4 : 12, 2);
}

bool isLive(int p) { return p == MONITOR || p == DETAILS || p == REACTOR; }

bool render() {
  strcpy(line, lastLine);
  char *f[MAX_FIELDS];
  int n = 0;
  char *save = nullptr;
  for (char *p = strtok_r(line, ";", &save); p && n < MAX_FIELDS;
       p = strtok_r(nullptr, ";", &save))
    f[n++] = p;
  if (n < 10 || strcmp(f[0], "S") != 0) {
    return false;
  }

  float v[9];
  for (int i = 1; i <= 8; i++) v[i] = atof(f[i]);
  cpuLoad = v[1]; cpuTemp = v[2]; gpuLoad = v[3]; gpuTemp = v[4];

  float down = 0;
  for (int i = 10; i < n; i++)
    if (!strncmp(f[i], "D:Download=", 11) && strstr(f[i], "MB/s")) down = atof(f[i] + 11);
  if (online) pcData(v[1], v[2], v[3], v[4], v[6] > 0 ? v[5] * 100 / v[6] : 0, down, atoi(f[9]));
  if (page == BUDDY) return true;
  header(f[9]);

  if (page == REACTOR) {
    sideBar(4, "CPU", v[1], v[2]);
    sideBar(264, "GPU", v[3], v[4]);
    return true;
  }
  if (page != MONITOR && page != DETAILS) return true;

  char *fans[MAX_FANS], *rows[MAX_DETAILS];
  int nf = 0, nd = 0;
  for (int i = 10; i < n; i++) {
    if (!strncmp(f[i], "F:", 2) && nf < MAX_FANS) fans[nf++] = f[i] + 2;
    if (!strncmp(f[i], "D:", 2) && nd < MAX_DETAILS) rows[nd++] = f[i] + 2;
  }
  if (page == DETAILS) {
    details(rows, nd);
    return true;
  }

  card(4, 24, "CPU", percent(v[1]), temperature(v[2]), levelColor(v[2]), v[1]);
  card(162, 24, "GPU", percent(v[3]), temperature(v[4]), levelColor(v[4]), v[3]);
  memoryCard(4, 108, "RAM", v[5], v[6]);
  memoryCard(162, 108, "VRAM", v[7], v[8]);
  fanStrip(fans, nf);
  return true;
}

void showPage(int p) {
  if (page == BUDDY && p != BUDDY) claudeClose();
  page = p;
  toastUntil = 0;
  if (p != REACTOR && fx.created()) fx.deleteSprite();
  if (p == REACTOR && !fx.created()) {
    fx.setColorDepth(8);  // 39 KB invece di 78 KB
    fx.createSprite(FX_W, FX_H);
    lastFrame = millis();
  }
  tft.fillScreen(BG);
  if (p == BUDDY) claudeOpen();
  else if (!online || !render()) {
    header("");
    if (isLive(p)) waiting();
  }
  if (const Button *b = buttonsFor(page))
    for (int i = 0; i < buttonCount(page); i++) drawButton(i, b[i], false);
  if (buttonsFor(page) && page != HOME) drawBack();
  if (page == CONFIRM) {
    drawBack();
    drawConfirm();
  }
  Serial.printf("P;%d\n", page);
}

void sendCommand(const char *cmd) {
  if (!online) { toast("PC non collegato"); return; }
  Serial.printf("CMD;%s\n", cmd);
}

void tap(int x, int y) {
  if (screenOff) {  // il primo tocco riaccende soltanto
    screenOff = false;
    backlight(brightness);
    return;
  }
  if (page == BUDDY && y >= 24) {
    claudeTap(x, y);
    return;
  }
  if (isLive(page) || (y < HEADER_H && page != HOME)) {
    pageBefore = -1;
    showPage(HOME);
    return;
  }
  if (page == CONFIRM) {
    if (y < 120 || y > 210) return;
    bool yes = x >= 165;
    if (!yes && x > 155) return;
    const char *cmd = pending->cmd;
    showPage(PC);
    if (yes) sendCommand(cmd);
    return;
  }
  const Button *set = buttonsFor(page);
  if (!set || y < HEADER_H || y >= 222) return;
  int c = pageCols(page);
  int i = constrain((x - 2) / buttonStep(page), 0, c - 1) + (y >= 130 ? c : 0);
  if (i >= buttonCount(page)) return;
  const Button &b = set[i];
  if (b.go >= 0) {
    showPage(b.go);
    return;
  }
  drawButton(i, b, true);
  delay(80);
  drawButton(i, b, false);
  if (b.light == 0) {
    screenOff = true;
    backlight(0);
  } else if (b.light > 0) {
    brightness = b.light;
    backlight(brightness);
    prefs.putInt("light", brightness);
  } else if (b.confirm) {
    pending = &b;
    showPage(CONFIRM);
  } else {
    sendCommand(b.cmd);
  }
}

void handleLine() {
  if (!strncmp(line, "M;", 2)) {
    toast(line + 2);
    return;
  }
  int x, y;
  if (sscanf(line, "T;%d;%d", &x, &y) == 2) {
    tap(x, y);
    return;
  }
  if (!strcmp(line, "SHOT")) {
    faceShot();
    return;
  }
  if (!strncmp(line, "K;", 2)) {
    tokenLine(line);
    return;
  }
  if (!strncmp(line, "N;", 2)) {
    songLine(line);
    return;
  }
  if (!strcmp(line, "BAR")) {
    barShot();
    return;
  }
  if (!strncmp(line, "A;", 2)) {
    musicLine(line);
    return;
  }
  if (!strncmp(line, "R;", 2)) {
    sceneForce(atoi(line + 2));
    return;
  }
  if (!strncmp(line, "F;", 2)) {
    claudeForce(atoi(line + 2));
    return;
  }
  if (!strncmp(line, "V;", 2)) {
    vscodeLine(line);
    return;
  }
  if (line[0] == '{') {  // messaggi di Claude via USB, per i test
    claudeLine(line);
    return;
  }
  strcpy(lastLine, line);
  if (!render()) {
    Serial.println("ERR");
    return;
  }
  lastData = millis();
  if (!online) {
    online = true;
    if (!screenOff) backlight(brightness);
    if (page != BUDDY) showPage(page == CONFIRM ? PC : page);
  }
  Serial.println("OK");
}

void checkTouch() {
  uint32_t now = millis();
  bool boot = !digitalRead(BOOT_BTN);
  bool touched = ts.touched();
  if (touched || boot) lastTouched = now;
  bool pressed = now - lastTouched < 60;
  // Tenendo premuto, si ripetono solo i pulsanti del volume.
  bool fresh = pressed && !wasPressed && now - lastPress > 150;
  bool repeat = pressed && wasPressed && touched && page == AUDIO && now - lastPress > 300;
  wasPressed = pressed;
  if (!fresh && !repeat) return;
  if (boot) {
    if (!fresh) return;
    lastPress = now;
    if (screenOff) tap(0, 0);
    else showPage(HOME);
    return;
  }
  TS_Point p = ts.getPoint();
  int x = constrain(map(p.x, 200, 3700, 0, 319), 0, 319);
  int y = constrain(map(p.y, 240, 3800, 0, 239), 0, 239);
  if (repeat && (y < 130 || (x >= 108 && x < 213))) return;
  lastPress = now;
  if (fresh) Serial.printf("TOUCH;%d;%d;%d;%d\n", x, y, p.x, p.y);
  tap(x, y);
}

void setup() {
  Serial.setRxBufferSize(2048);
  Serial.begin(115200);
  prefs.begin("monitor");
  brightness = prefs.getInt("light", 100);
  pinMode(BOOT_BTN, INPUT_PULLUP);
  tft.init();
  tft.setRotation(1);
  ledcSetup(0, 5000, 8);
  ledcAttachPin(TFT_BL, 0);
  backlight(brightness);
  touchSPI.begin(25, 39, 32, 33);
  ts.begin(touchSPI);
  ts.setRotation(1);
  showPage(BUDDY);
  claudeInit();
  Serial.printf("READY heap=%u\n", ESP.getFreeHeap());
}

void loop() {
  while (Serial.available()) {
    char c = Serial.read();
    if (c == '\n') {
      line[lineLen] = 0;
      if (!overflow && lineLen) handleLine();
      lineLen = 0;
      overflow = false;
    } else if (c != '\r') {
      if (lineLen < sizeof(line) - 1) line[lineLen++] = c;
      else overflow = true;
    }
  }
  if (online && millis() - lastData > TIMEOUT_MS) {
    online = false;
    if (page != BUDDY) showPage(page == CONFIRM ? PC : page);
  }
  claudePoll();
  static uint32_t lastUrgent = 0;
  uint32_t urgent = claudeUrgent();
  bool fresh = urgent && urgent != lastUrgent;
  lastUrgent = urgent;
  if (fresh && (page != BUDDY || screenOff)) {  // Claude ha bisogno di te
    if (page != BUDDY) {
      pageBefore = page == CONFIRM ? PC : page;
      showPage(BUDDY);
    }
    screenOff = false;
    backlight(brightness);
  }
  if (!urgent && pageBefore >= 0) {
    int back = pageBefore;
    pageBefore = -1;
    if (page == BUDDY) showPage(back);
  }
  if (online || claudeLive() || urgent) lastActive = millis();
  if (!screenOff && millis() - max(lastActive, lastPress) > SCREEN_OFF_MS) {
    screenOff = true;
    autoOff = true;
    backlight(0);
  } else if (autoOff && screenOff && millis() - lastActive < 1000) {
    screenOff = false;
    backlight(brightness);
  }
  if (!screenOff) autoOff = false;
  if (page == BUDDY && !screenOff) claudeDraw();
  if (toastUntil && millis() > toastUntil) {
    toastUntil = 0;
    tft.fillRect(0, 223, 320, 17, BG);
  }
  if (online && !screenOff && page == REACTOR && millis() - lastFrame >= 33) drawReactor();
  checkTouch();
  delay(5);
}
