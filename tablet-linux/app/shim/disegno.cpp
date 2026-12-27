#include <TFT_eSPI.h>
#include "caratteri.h"
int dirty0 = 1 << 30, dirty1 = -1;   // righe da rimandare allo schermo
extern TFT_eSPI tft;
static inline int R(float v) { return (int)lrintf(v); }
void TFT_eSPI::touchRows(int a, int b) { if (this == &tft) { dirty0 = min(dirty0, max(a, 0)); dirty1 = max(dirty1, min(b, bh)); } }
void TFT_eSPI::init() { bw = R(320 * SC); bh = R(240 * SC); depth = 16; b16.assign(bw * bh, 0); }
void TFT_eSPI::run(int x0, int x1, int y, uint32_t c) {
  if ((unsigned)y >= (unsigned)bh) return;
  x0 = max(x0, 0); x1 = min(x1, bw);
  if (x0 >= x1) return;
  if (depth == 4) memset(&b8[y * bw + x0], c, x1 - x0);
  else if (dietro && (c == 0 || c == 0x18E3)) memcpy(&b16[y * bw + x0], dietro + y * passo + x0, (x1 - x0) * 2);
  else std::fill(&b16[y * bw + x0], &b16[y * bw + x0] + (x1 - x0), (uint16_t)c);
}
void TFT_eSPI::fillRect(float x, float y, float w, float h, uint32_t c) {
  y += shift;
  if (w <= 0 || h <= 0) return;
  int a = R(x * SC), b = R((x + w) * SC), y0 = max(0, R(y * SC)), y1 = min(bh, R((y + h) * SC));
  for (int j = y0; j < y1; j++) run(a, b, j, c);
  touchRows(y0, y1);
}
void TFT_eSPI::polyPx(const float *X, const float *Y, int n, uint32_t c) {
  float lo = 1e9f, hi = -1e9f;
  for (int i = 0; i < n; i++) { lo = min(lo, Y[i]); hi = max(hi, Y[i]); }
  int y0 = max(0, (int)floorf(max(lo, 0.0f))), y1 = min(bh - 1, (int)ceilf(min(hi, (float)bh)));
  for (int y = y0; y <= y1; y++) {
    float yy = y + 0.5f, a = 1e9f, b = -1e9f;
    for (int i = 0, j = n - 1; i < n; j = i++) {
      if ((Y[i] <= yy) == (Y[j] <= yy)) continue;
      float x = X[i] + (yy - Y[i]) * (X[j] - X[i]) / (Y[j] - Y[i]);
      a = min(a, x); b = max(b, x);
    }
    if (a <= b) run(R(max(a, -9.0f)), max(R(min(b, 9999.0f)), R(max(a, -9.0f)) + 1), y, c);
  }
  touchRows(y0, y1 + 1);
}
// rientro del bordo arrotondato: d = distanza dal lato, r = raggio
static inline float inset(float d, float r) { return d >= r ? 0 : r - sqrtf(max(0.0f, r * r - (r - d) * (r - d))); }
void TFT_eSPI::fillRoundRect(float x, float y, float w, float h, float r, uint32_t c) {
  y += shift;
  if (w <= 0 || h <= 0) return;
  float X = x * SC, Y = y * SC, W = w * SC, H = h * SC, q = min(r * SC, min(W, H) / 2);
  int y0 = max(0, R(Y)), y1 = min(bh, R(Y + H));
  for (int j = y0; j < y1; j++) { float d = j + 0.5f - Y, i = inset(max(0.0f, min(d, H - d)), q); run(R(X + i), R(X + W - i), j, c); }
  touchRows(y0, y1);
}
void TFT_eSPI::drawRoundRect(float x, float y, float w, float h, float r, uint32_t c) {
  y += shift;
  float X = x * SC, Y = y * SC, W = w * SC, H = h * SC, q = min(r * SC, min(W, H) / 2), t = SC;
  int y0 = max(0, R(Y)), y1 = min(bh, R(Y + H));
  for (int j = y0; j < y1; j++) {
    float d = max(0.0f, min(j + 0.5f - Y, H - (j + 0.5f - Y))), i = inset(d, q);
    if (d < t) { run(R(X + i), R(X + W - i), j, c); continue; }
    float k = t + inset(d - t, max(0.0f, q - t));
    run(R(X + i), R(X + k), j, c); run(R(X + W - k), R(X + W - i), j, c);
  }
  touchRows(y0, y1);
}
void TFT_eSPI::fillEllipse(float x, float y, float rx, float ry, uint32_t c) {
  y += shift;
  float X = (x + .5f) * SC, Y = (y + .5f) * SC, A = (rx + .5f) * SC, B = (ry + .5f) * SC;
  if (A <= 0 || B <= 0) return;
  int y0 = max(0, R(Y - B)), y1 = min(bh, R(Y + B));
  for (int j = y0; j < y1; j++) { float d = (j + .5f - Y) / B, w = A * sqrtf(max(0.0f, 1 - d * d)); run(R(X - w), R(X + w), j, c); }
  touchRows(y0, y1);
}
void TFT_eSPI::drawEllipse(float x, float y, float rx, float ry, uint32_t c) {
  y += shift;
  float X = (x + .5f) * SC, Y = (y + .5f) * SC, A = (rx + .5f) * SC, B = (ry + .5f) * SC, a = A - SC, b = B - SC;
  int y0 = max(0, R(Y - B)), y1 = min(bh, R(Y + B));
  for (int j = y0; j < y1; j++) {
    float d = (j + .5f - Y) / B, w = A * sqrtf(max(0.0f, 1 - d * d)), e = (j + .5f - Y) / b, v = fabsf(e) < 1 ? a * sqrtf(1 - e * e) : 0;
    run(R(X - w), R(X - v), j, c); run(R(X + v), R(X + w), j, c);
  }
  touchRows(y0, y1);
}
void TFT_eSPI::fillTriangle(float a, float b, float c, float d, float e, float f, uint32_t col) {
  b += shift; d += shift; f += shift;
  float X[3] = {(a + .5f) * SC, (c + .5f) * SC, (e + .5f) * SC}, Y[3] = {(b + .5f) * SC, (d + .5f) * SC, (f + .5f) * SC};
  polyPx(X, Y, 3, col);
}
void TFT_eSPI::drawWideLine(float x0, float y0, float x1, float y1, float w, uint32_t c, uint32_t) {
  float dx = x1 - x0, dy = y1 - y0, l = hypotf(dx, dy), h = w / 2 * SC;
  if (l < 1e-3f) { fillCircle(x0, y0, w / 2 - .5f, c); return; }
  float nx = -dy / l * h, ny = dx / l * h, A = (x0 + .5f) * SC, B = (y0 + shift + .5f) * SC, C = (x1 + .5f) * SC, D = (y1 + shift + .5f) * SC;
  float X[4] = {A + nx, C + nx, C - nx, A - nx}, Y[4] = {B + ny, D + ny, D - ny, B - ny};
  polyPx(X, Y, 4, c);
  if (w > 2) { fillCircle(x0, y0, w / 2 - .5f, c); fillCircle(x1, y1, w / 2 - .5f, c); }
}
// Come TFT_eSPI: 0 gradi in basso, senso orario.
void TFT_eSPI::drawArc(float x, float y, float r, float ir, int a0, int a1, uint32_t c, uint32_t) {
  if (a1 <= a0) a1 += 360;
  float X = (x + .5f) * SC, Y = (y + shift + .5f) * SC, A = (r + .5f) * SC, B = (ir - .5f) * SC;
  for (float a = a0; a < a1; a += 5) {
    float p = a * DEG_TO_RAD, q = min(a + 5.3f, (float)a1) * DEG_TO_RAD;
    float U[4] = {X - A * sinf(p), X - A * sinf(q), X - B * sinf(q), X - B * sinf(p)};
    float V[4] = {Y + A * cosf(p), Y + A * cosf(q), Y + B * cosf(q), Y + B * cosf(p)};
    polyPx(U, V, 4, c);
  }
}
uint16_t TFT_eSPI::alphaBlend(int a, uint16_t f, uint16_t b) {
  a = constrain(a, 0, 255);
  int r = ((f >> 11) * a + (b >> 11) * (255 - a)) / 255, g = ((f >> 5 & 63) * a + (b >> 5 & 63) * (255 - a)) / 255, u = ((f & 31) * a + (b & 31) * (255 - a)) / 255;
  return r << 11 | g << 5 | u;
}
void TFT_eSPI::readRect(int x, int y, int w, int h, uint16_t *o) {
  for (int j = 0; j < h; j++) for (int i = 0; i < w; i++) *o++ = b16[min(bh - 1, R((y + j + .5f) * SC)) * bw + min(bw - 1, R((x + i + .5f) * SC))];
}
static const Carattere &face(int f, int size) { return CARATTERI[f == 4 ? (size > 1 ? 4 : 3) : f == 2 ? (size > 1 ? 2 : 1) : 0]; }
float TFT_eSPI::widthF(const char *s, int f) {
  const Carattere &F = face(f, tsize); float w = 0;
  for (; *s; s++) w += F.g[constrain(*s, 32, 126) - 32].adv / 16.0f;
  return w / SC;
}
int TFT_eSPI::drawString(const String &s, float x, float y, int f) {
  const Carattere &F = face(f, tsize); float w = widthF(s.c_str(), f), h = F.h / SC;
  int col = datum % 3; if (col == 1) x -= w / 2; else if (col == 2) x -= w;
  if (datum >= ML_DATUM) y -= h / 2;
  y += shift;
  float px = x * SC; int Y = R(y * SC);
  if (tbg != tcol) for (int j = max(Y, 0); j < min(Y + F.h, bh); j++) run(R(px), R(px + w * SC), j, tbg);
  for (const char *p = s.c_str(); *p; p++) {
    const Glifo &g = F.g[constrain(*p, 32, 126) - 32]; int X = R(px) + g.ox;
    const uint8_t *a = F.dati + g.at;
    for (int j = 0; j < g.h; j++) {
      int yy = Y + g.oy + j; if ((unsigned)yy >= (unsigned)bh) continue;
      for (int i = 0; i < g.w; i++) {
        int v = a[j * g.w + i], xx = X + i; if (v < 8 || (unsigned)xx >= (unsigned)bw || xx < clip0 || xx >= clip1) continue;
        if (depth == 4) { if (v > 110) b8[yy * bw + xx] = tcol; }
        else { uint16_t &d = b16[yy * bw + xx]; d = v > 247 ? tcol : alphaBlend(v, tcol, d); }
      }
    }
    px += g.adv / 16.0f;
  }
  touchRows(Y, Y + F.h + 4);
  return ceilf(w);
}
void *TFT_eSprite::createSprite(int w, int h) {
  lw = w; lh = h; bw = R(w * SC); bh = R(h * SC);
  if (depth == 4) { b16.clear(); b8.assign(bw * bh, 0); } else { b8.clear(); b16.assign(bw * bh, 0); }
  return getPointer();
}
void TFT_eSprite::fillSprite(uint32_t c) { if (depth == 4) memset(b8.data(), c, b8.size()); else std::fill(b16.begin(), b16.end(), (uint16_t)c); }
void TFT_eSprite::scanlines(int h) {  // righe "da ologramma" della faccia
  int per = R(4 * SC), n = min(bh, R(h * SC));
  for (int y = R(SC); y < n; y++) if ((y - R(SC)) % per < 3) for (uint8_t *p = &b8[y * bw], *e = p + bw; p < e; p++) if (*p > 7 && *p < 16) *p -= 4;
}
void TFT_eSprite::pushSprite(int x, int y, int sx, int sy, int w, int h) {
  int X = R(x * SC), Y = R(y * SC), U = R(sx * SC), V = R(sy * SC), W = min(min(R(w * SC), bw - U), up->bw - X), H = min(min(R(h * SC), bh - V), up->bh - Y);
  for (int j = 0; j < H; j++) {
    uint16_t *d = &up->b16[(Y + j) * up->bw + X];
    if (depth == 4) { const uint8_t *s = &b8[(V + j) * bw + U]; for (int i = 0; i < W; i++) d[i] = pal[s[i] & 31]; }
    else memcpy(d, &b16[(V + j) * bw + U], W * 2);
  }
  if (up == &tft) { dirty0 = min(dirty0, max(Y, 0)); dirty1 = max(dirty1, Y + H); }
}
