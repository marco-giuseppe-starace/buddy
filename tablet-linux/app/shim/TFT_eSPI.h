// Stesse funzioni di TFT_eSPI, ma ogni forma viene disegnata a 10/3 della misura: 320x240 -> 1066x800.
#pragma once
#include <Arduino.h>
#include <vector>
enum { TFT_BLACK = 0, TFT_WHITE = 0xFFFF, TFT_RED = 0xF800, TFT_GREEN = 0x07E0, TFT_CYAN = 0x07FF, TFT_MAGENTA = 0xF81F,
       TFT_YELLOW = 0xFFE0, TFT_ORANGE = 0xFDA0 };
enum { TL_DATUM, TC_DATUM, TR_DATUM, ML_DATUM, MC_DATUM, MR_DATUM };
constexpr float SC = 10 / 3.0f;
class TFT_eSPI {
 public:
  float shift = 0;   // sposta in basso tutto cio' che si disegna
  int bw = 0, bh = 0, depth = 16;   // misure vere del buffer
  const uint16_t *dietro = nullptr; int passo = 0;   // fondo del Menu: prende il posto del nero e del colore dei tasti
  std::vector<uint8_t> b8; std::vector<uint16_t> b16;
  int clip0 = 0, clip1 = 1 << 30;   // il testo si disegna solo fra queste colonne (pixel veri)
  virtual ~TFT_eSPI() {}
  void init(); void setRotation(int) {}
  void run(int x0, int x1, int y, uint32_t c);           // [x0,x1) in pixel veri
  void polyPx(const float *X, const float *Y, int n, uint32_t c);
  void fillRect(float x, float y, float w, float h, uint32_t c);
  void fillScreen(uint32_t c) { fillRect(0, 0, 4000, 4000, c); }
  void fillRoundRect(float x, float y, float w, float h, float r, uint32_t c);
  void drawRoundRect(float x, float y, float w, float h, float r, uint32_t c);
  void fillEllipse(float x, float y, float rx, float ry, uint32_t c);
  void drawEllipse(float x, float y, float rx, float ry, uint32_t c);
  void fillCircle(float x, float y, float r, uint32_t c) { fillEllipse(x, y, r, r, c); }
  void drawCircle(float x, float y, float r, uint32_t c) { drawEllipse(x, y, r, r, c); }
  void fillTriangle(float a, float b, float c, float d, float e, float f, uint32_t col);
  void drawWideLine(float x0, float y0, float x1, float y1, float w, uint32_t c, uint32_t bg = 0);
  void drawLine(float x0, float y0, float x1, float y1, uint32_t c) { drawWideLine(x0, y0, x1, y1, 1, c); }
  void drawFastHLine(float x, float y, float w, uint32_t c) { fillRect(x, y, w, 1, c); }
  void drawPixel(float x, float y, uint32_t c) { fillRect(x, y, 1, 1, c); }
  void drawArc(float x, float y, float r, float ir, int a0, int a1, uint32_t c, uint32_t bg);
  static uint16_t color565(int r, int g, int b) { return (r & 0xF8) << 8 | (g & 0xFC) << 3 | b >> 3; }
  static uint16_t alphaBlend(int a, uint16_t fg, uint16_t bg);
  void readRect(int x, int y, int w, int h, uint16_t *out);
  // testo
  int font = 1, tsize = 1, datum = TL_DATUM; uint32_t tcol = 0xFFFF, tbg = 0xFFFF; float curX = 0, curY = 0;
  void setTextColor(uint32_t c) { tcol = tbg = c; }
  void setTextColor(uint32_t c, uint32_t bg) { tcol = c; tbg = bg; }
  void setTextDatum(int d) { datum = d; }
  void setTextFont(int f) { font = f; }
  void setTextSize(int s) { tsize = s; }
  void setTextWrap(bool) {}
  void setCursor(float x, float y) { curX = x; curY = y; }
  float widthF(const char *s, int f);
  int textWidth(const String &s, int f) { return ceilf(widthF(s.c_str(), f)); }
  int drawString(const String &s, float x, float y, int f);
  void print(const char *s) { int d = datum; datum = TL_DATUM; curX += drawString(s, curX, curY, font); datum = d; }
  void printf(const char *f, ...) { char t[128]; va_list a; va_start(a, f); vsnprintf(t, sizeof t, f, a); va_end(a); print(t); }
 protected:
  void touchRows(int y0, int y1);
};
class TFT_eSprite : public TFT_eSPI {
  TFT_eSPI *up; uint16_t pal[32] = {}; int lw = 0, lh = 0;
 public:
  TFT_eSprite(TFT_eSPI *p) : up(p) {}
  bool created() const { return bw > 0; }
  void setColorDepth(int d) { depth = d; }
  void setBitmapColor(uint32_t, uint32_t) {}
  void *createSprite(int w, int h);
  void deleteSprite() { bw = bh = 0; }
  void fillSprite(uint32_t c);
  void createPalette(const uint16_t *p) { memcpy(pal, p, 32); }
  void extra(const uint16_t *p) { memcpy(pal + 16, p, 32); }   // altri 16 colori, solo sul tablet
  uint16_t getPaletteColor(int i) { return pal[i]; }
  void *getPointer() { return b8.empty() ? (void *)b16.data() : b8.data(); }
  void scanlines(int h);
  void pushSprite(int x, int y) { pushSprite(x, y, 0, 0, lw, lh); }
  void pushSprite(int x, int y, int sx, int sy, int w, int h);
};
