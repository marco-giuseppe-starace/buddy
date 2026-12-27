// Faccia con occhi luminosi. Sprite a 4 bit: 16 sfumature di un solo colore, 25 KB.
#include "claude.h"
#include <TFT_eSPI.h>

extern TFT_eSPI tft;
TFT_eSprite canvas(&tft);  // condiviso con la gara (race.cpp)
static TFT_eSprite &f = canvas;

// Forma degli occhi; ogni valore scivola verso quello dell'espressione attuale.
// lid: palpebra (0-1), tilt: inclinazione (+ arrabbiato, - triste), smile: guancia da sotto (0-1)
struct Shape { float w, h, dx, dy, lid, tilt, smile; };
static Shape s = {84, 6, 0, 0, 0, 0, 0};
static float rgb[3] = {0, 220, 255};
static uint32_t last, nextBlink, blinkAt, nextLook;
static float lookX, lookY;

void faceOpen() {
  if (f.created()) return;
  f.setColorDepth(4);
  f.createSprite(FACE_W, FACE_H);
  last = millis();
}
void faceClose() { if (f.created()) f.deleteSprite(); }

static void palette() {
  uint16_t p[16];
  for (int i = 0; i < 16; i++) {
    float k = i / 13.0f, white = i > 13 ? (i - 13) * 0.22f : 0;
    k = min(1.0f, k * k * 0.75f + k * 0.25f);
    int c[3];
    for (int j = 0; j < 3; j++) c[j] = rgb[j] * k + (255 - rgb[j] * k) * white;
    p[i] = tft.color565(c[0], c[1], c[2]);
  }
  f.createPalette(p);
}

static void heart(int x, int y, float r) {
  for (int i = 0; i < 6; i++) {
    float q = r + (5 - i) * 2;
    int c = i == 5 ? 13 : i + 1;
    f.fillCircle(x - q * 0.5f, y - q * 0.3f, q * 0.56f, c);
    f.fillCircle(x + q * 0.5f, y - q * 0.3f, q * 0.56f, c);
    f.fillTriangle(x - q * 1.0f, y - q * 0.02f, x + q * 1.0f, y - q * 0.02f, x, y + q, c);
  }
}

// Goccia di sudore, frecce, spirali, occhiali: gli accessori delle espressioni.
static void drop(int x, int y, int r) {
  f.fillCircle(x, y, r, 14);
  f.fillTriangle(x - r, y - 1, x + r, y - 1, x, y - r * 2.6f, 14);
}

static void spiral(int cx, int cy, float k, float rot) {
  for (int pass = 0; pass < 2; pass++)
    for (float a = 0; a < 17; a += 0.2f) {
      float r = a * 2.5f * k;
      f.fillCircle(cx + r * cosf(a + rot), cy + r * sinf(a + rot), pass ? 2 : 5 * k, pass ? 13 : 4);
    }
}

static void shades(int cy, float k, float t) {
  int w = 112 * k, h = 66 * k, gap = 64 * k, c = FACE_W / 2;
  for (int i = 0; i < 5; i++) {
    int e = (4 - i) * 2, col = i == 4 ? 13 : i + 1;
    f.fillRoundRect(c - gap - w / 2 - e, cy - h / 2 - e, w + 2 * e, h + 2 * e, 18 * k + e, col);
    f.fillRoundRect(c + gap - w / 2 - e, cy - h / 2 - e, w + 2 * e, h + 2 * e, 18 * k + e, col);
  }
  f.fillRect(c - gap - w / 2 - 14 * k, cy - h / 2, 2 * (gap + w / 2 + 14 * k), 11 * k, 13);
  int m = 5 * k;
  for (int s = -1; s <= 1; s += 2) {
    int x = c + s * gap - w / 2 + m, iw = w - 2 * m, y = cy - h / 2 + 11 * k, ih = h - 11 * k - m;
    f.fillRoundRect(x, y, iw, ih, 14 * k, 2);
    int g = fmodf(t * 0.45f, 1) * (iw + 160) - 60;  // riflesso che scorre
    for (int yy = 3; yy < ih - 3; yy++)
      for (int j = 0; j < 16 * k; j++) {
        int xx = g - yy / 2 + j + (j > 10 * k ? 6 : 0);
        if (xx > 8 && xx < iw - 8) f.drawPixel(x + xx, y + yy, 9);
      }
  }
}

// Cuffie: archetto e padiglioni, inclinati con la testa. Le barre seguono il volume.
static void headphones(float dx, float tilt, float dy) {
  for (int pass = 0; pass < 2; pass++)
    for (float a = 0; a <= PI; a += 0.025f)
      f.fillCircle(160 + dx * 0.6f + 128 * cosf(a), 72 + dy - 60 * sinf(a) + tilt * cosf(a), pass ? 3 : 6, pass ? 11 : 3);
  for (int s = -1; s <= 1; s += 2) {
    int x = 160 + dx * 0.6f + s * 132, y = 84 + dy + s * tilt;
    f.fillRoundRect(x - 15, y - 33, 30, 66, 12, 3);
    f.fillRoundRect(x - 12, y - 30, 24, 60, 10, 12);
    f.fillRoundRect(x - 5, y - 18, 10, 36, 5, 5 + 9 * danceLevel);
  }
}

static void note(int x, int y, int c) {
  f.fillCircle(x, y, 4, c); f.fillCircle(x + 13, y - 3, 4, c);
  f.fillRect(x + 2, y - 18, 2, 18, c); f.fillRect(x + 15, y - 21, 2, 18, c);
  f.fillTriangle(x + 2, y - 18, x + 16, y - 21, x + 16, y - 17, c);
  f.fillTriangle(x + 2, y - 18, x + 16, y - 17, x + 2, y - 14, c);
}

static void eye(int cx, int cy, float k, float open, int side) {
  int w = s.w * k, h = max(5.0f, s.h * open * k);
  int glow = 6;
  for (int i = 0; i <= glow; i++) {
    int e = (glow - i) * 2, r = min(min(w, h) / 2, (int)(26 * k)) + e;
    f.fillRoundRect(cx - w / 2 - e, cy - h / 2 - e, w + 2 * e, h + 2 * e, r, i == glow ? 12 : i + 1);
  }
  if (h > 24 * k) {  // centro piu' chiaro
    int m = 9 * k;
    f.fillRoundRect(cx - w / 2 + m, cy - h / 2 + m, w - 2 * m, h - 2 * m, max(2, (int)(18 * k)), 14);
  }
  int L = cx - w / 2 - 14, R = cx + w / 2 + 14, T = cy - h / 2 - 14;
  if (s.lid > 0.02f || fabsf(s.tilt) > 0.02f) {
    float y = T + 14 + h * s.lid, d = h * s.tilt * 0.5f * side;
    int yl = y - d, yr = y + d;
    f.fillRect(L, T, R - L, max(0, min(yl, yr) - T), 0);
    f.fillTriangle(L, min(yl, yr) - 1, R, min(yl, yr) - 1, yl > yr ? L : R, max(yl, yr), 0);
  }
  if (s.smile > 0.02f)
    f.fillEllipse(cx, cy + h / 2 + 14 + h * (0.55f - 0.55f * s.smile), w / 2 + 12, h * 0.55f + 8, 0);
}

void faceDraw(uint8_t mood, int y, bool small) {
  if (!f.created()) return;
  uint32_t now = millis();
  float dt = min((now - last) / 1000.0f, 0.1f), t = now / 1000.0f;
  last = now;
  static const Shape SHAPES[] = {
    {84, 7, 0, 14, 0, 0, 0},         // dorme
    {82, 88, 0, 0, 0, 0, 0},         // tranquillo
    {84, 74, 0, 4, 0.22f, 0.10f, 0}, // al lavoro
    {92, 104, 0, 0, 0, 0, 0},        // ti chiama
    {92, 84, 0, 0, 0, 0, 1},         // festeggia
    {80, 74, 0, 8, 0.18f, -0.5f, 0}, // triste
    {84, 84, 0, 0, 0, 0, 0},         // innamorato
    {86, 70, 0, -4, 0.30f, -0.25f, 0}, // ha caldo
    {80, 80, 0, 0, 0, 0, 0},         // spirali
    {84, 84, 0, 0, 0, 0, 0},         // occhiali da sole
    {90, 76, 0, 0, 0.18f, 0.40f, 0}, // turbo
    {74, 72, 0, 14, 0.10f, 0, 0},    // guarda i download
    {90, 78, 0, 0, 0.20f, 0.75f, 0}, // arrabbiato
    {82, 88, 0, 0, 0, 0, 0},         // occhiolino
    {86, 80, 0, 0, 0.30f, 0, 0},     // sospettoso
    {70, 104, 0, -8, 0, 0, 0},       // sorpreso
    {88, 80, 0, 0, 0, 0, 0.9f},      // risatina
    {84, 60, 0, -8, 0.35f, -0.15f, 0}, // sbadiglio
    {84, 78, 0, 6, 0, 0, 0.55f}};      // balla
  static const uint8_t COLORS[][3] = {{0, 110, 170}, {0, 220, 255}, {0, 220, 255}, {255, 150, 0},
                                      {40, 255, 140}, {90, 120, 255}, {255, 50, 120},
                                      {255, 70, 10}, {190, 70, 255}, {0, 220, 255}, {255, 210, 0}, {60, 160, 255},
                                      {255, 20, 20}, {0, 220, 255}, {0, 220, 255}, {0, 220, 255}, {0, 220, 255},
                                      {0, 160, 220}, {0, 220, 255}};
  Shape g = SHAPES[mood];
  if (mood == M_IDLE) {
    if (now > nextLook) {
      bool center = random(3) == 0;
      lookX = center ? 0 : random(-34, 35);
      lookY = center ? 0 : random(-12, 13);
      nextLook = now + random(900, 3200);
    }
    g.dx = lookX; g.dy = lookY;
  } else if (mood == M_BUSY) {  // legge: scorre a destra e torna a capo
    float r = fmodf(t, 1.6f) / 1.6f;
    g.dx = r < 0.8f ? -30 + 75 * r : 30 - 300 * (r - 0.8f);
    g.dy = 6;
  } else if (mood == M_SLEEP) {
    g.dy += 4 * sinf(t * 1.6f);
  } else if (mood == M_ATTENTION) {
    g.dy = -7 * fabsf(sinf(t * 5));
  } else if (mood == M_CELEBRATE) {
    g.dy = 6 - 16 * fabsf(sinf(t * 7));
  } else if (mood == M_HOT) {
    g.dy += 3 * sinf(t * 9);
  } else if (mood == M_TURBO || mood == M_ANGRY) {
    g.dx = random(-5, 6);
    g.dy = random(-4, 5);
  } else if (mood == M_SUSPECT) {
    g.dx = 30 * sinf(t * 2.2f);
  } else if (mood == M_GIGGLE) {
    g.dy = 5 * sinf(t * 22);
  }
  static uint32_t lastCount = 0, stepAt = 0;
  static int stepSide = 1;
  static float headTilt = 0, hue = 0;
  uint8_t tint[3] = {COLORS[mood][0], COLORS[mood][1], COLORS[mood][2]};
  if (mood == M_DANCE) {
    // Un passo a ogni battito; se il ritmo non si sente, va a tempo da solo.
    if (danceCount != lastCount || (now - danceBeat > 1100 && now - stepAt > 520)) {
      lastCount = danceCount;
      stepAt = now;
      stepSide = -stepSide;
      hue += 0.13f;
    }
    float hit = expf(-(float)(now - stepAt) / 130.0f);
    g.dx = stepSide * 17;
    g.dy = 4 + 14 * hit;
    g.h -= 22 * hit;
    g.w += 10 * hit;
    headTilt += (stepSide * 10 - headTilt) * min(1.0f, dt * 12);
    for (int i = 0; i < 3; i++) tint[i] = 140 + 115 * cosf(TWO_PI * (hue + i / 3.0f));
  }
  float k = 1 - expf(-dt * 14);
  float *a = &s.w, *b = &g.w;
  for (int i = 0; i < 7; i++) a[i] += (b[i] - a[i]) * k;
  for (int i = 0; i < 3; i++) rgb[i] += (tint[i] - rgb[i]) * k * 0.6f;
  palette();

  float open = 1;
  if (mood == M_IDLE || mood == M_BUSY || mood == M_ATTENTION) {
    if (now > nextBlink) {
      blinkAt = now;
      nextBlink = now + (random(5) ? random(2000, 5500) : 260);  // ogni tanto doppio
    }
    float q = (now - blinkAt) / 200.0f;
    if (q < 1) open = max(0.06f, fabsf(1 - 2 * q));
  }

  f.fillSprite(0);
  int H = small ? FACE_SMALL_H : FACE_H;
  float z = small ? 0.42f : 1;
  int cx = FACE_W / 2 + s.dx * z, cy = H / 2 + s.dy * z, gap = 62 * z;
  if (mood == M_TURBO && !small)  // scie di velocita'
    for (int i = 0; i < 12; i++) {
      int len = 30 + i * 37 % 50, x = FACE_W - (int)(t * (500 + i * 40) + i * 97) % (FACE_W + 100);
      f.fillRect(x, 6 + i * 13, len, 2, 4 + i % 4);
    }
  if (mood == M_SPIRAL) {
    spiral(cx - gap, cy, z, -t * 5);
    spiral(cx + gap, cy, z, -t * 5);
  } else if (mood == M_COOL) {
    shades(cy + 5 * z * sinf(t * 6), z, t);
  } else if (mood == M_HEART) {
    float r = (34 + 5 * sinf(t * 9)) * z;
    heart(cx - gap, cy, r);
    heart(cx + gap, cy, r);
  } else {
    // l'occhio verso cui guarda e' un po' piu' grande: da' profondita'
    float p = s.dx / 34 * 0.09f;
    float left = open, right = open;
    if (mood == M_WINK) right = 0.07f;
    if (mood == M_SUSPECT) left = 0.55f;
    int lean = mood == M_DANCE ? headTilt * 0.6f : 0;
    eye(cx - gap, cy - lean, z * (1 - p), left, 1);
    eye(cx + gap, cy + lean, z * (1 + p), right, -1);
  }
  if (!small) {
    int c = FACE_W / 2;
    if (mood == M_DANCE) {
      headphones(s.dx, headTilt, s.dy * 0.4f);
      // Canta solo se c'e' una voce; altrimenti bocca chiusa e sorriso.
      static float mouth = 0;
      mouth += ((danceVoice ? 5 + 9 * danceLevel : 0) - mouth) * min(1.0f, dt * 16);
      int mx = c + s.dx, my = 138 + s.dy * 0.4f;
      if (mouth > 2.5f) {
        f.fillEllipse(mx, my, 14, mouth, 12);
        f.fillEllipse(mx, my, 10, max(1.0f, mouth - 4), 0);
      } else {
        f.fillEllipse(mx, my - 3, 16, 8, 12);
        f.fillEllipse(mx, my - 6, 18, 7, 0);
      }
      for (int i = 0; i < 2; i++) {
        float q = fmodf(t * 0.4f + i * 0.5f, 1);
        note((i ? 288 : 12) + 5 * sinf(q * 12), 158 - 130 * q, 4 + 10 * (1 - q));
      }
    } else if (mood == M_HOT) {
      for (int i = 0; i < 4; i++) {
        float q = fmodf(t * 0.6f + i * 0.27f, 1);
        drop((i & 1 ? 284 : 36) + (i > 1 ? 14 : -10), 20 + 130 * q * q, 7);
      }
      int m = 7 + 4 * sinf(t * 9);  // ansima
      f.fillEllipse(c, 142, 15, m, 11);
    } else if (mood == M_SURPRISE) {
      f.fillEllipse(c, 142, 9, 11, 12);
      f.fillEllipse(c, 142, 5, 7, 0);
    } else if (mood == M_YAWN) {
      float q = 0.5f + 0.5f * sinf(t * 2.5f);
      f.fillEllipse(c, 136, 12 + 5 * q, 4 + 15 * q, 12);
      f.fillEllipse(c, 136, 8 + 5 * q, max(1.0f, 15 * q), 0);
    } else if (mood == M_GIGGLE || mood == M_WINK || mood == M_COOL) {
      int y = mood == M_COOL ? 134 : 132, x = mood == M_COOL ? c + 8 : c;
      f.fillEllipse(x, y, 18, 11, 12);
      f.fillEllipse(x, y - 4, 20, 9, 0);
    } else if (mood == M_ANGRY) {
      f.fillRect(c - 16, 140, 32, 5, 12);
    } else if (mood == M_DOWN) {
      for (int i = 0; i < 3; i++) {
        int y = 8 + (int)(t * 90 + i * 46) % 138;
        f.fillRect(c - 3, y - 12, 7, 12, 13);
        f.fillTriangle(c - 10, y, c + 10, y, c, y + 11, 13);
      }
    }
  }
  // Righe da schermo olografico
  for (int yy = 1; yy < H; yy += 4)
    for (int x = 20; x < FACE_W - 20; x++) {
      int v = f.readPixelValue(x, yy);
      if (v > 7) f.drawPixel(x, yy, v - 4);
    }
  if (mood == M_SLEEP && !small) {
    f.setTextFont(2);
    for (int i = 0; i < 3; i++) {
      float q = fmodf(t * 0.35f + i / 3.0f, 1);
      f.setTextSize(q > 0.5f ? 2 : 1);
      f.setTextColor(3 + 10 * (1 - q));
      f.setCursor(236 + 40 * q + 5 * sinf(q * 9), 62 - 58 * q);
      f.print("z");
    }
  }
  f.pushSprite(0, y, 0, 0, FACE_W, H);
}

void faceShot() {
  if (!f.created()) { Serial.println("NOSHOT"); return; }
  Serial.printf("SHOT;%d;%d\n", FACE_W, FACE_H);
  for (int i = 0; i < 16; i++) {
    uint16_t c = f.getPaletteColor(i);
    Serial.write(c >> 8); Serial.write(c & 255);
  }
  Serial.write((uint8_t *)f.getPointer(), FACE_W * FACE_H / 2);
}
