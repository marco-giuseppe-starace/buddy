// Trova i visi in un'immagine in bianco e nero. Metodo e dati (facefinder) di "pico", Nenad Markus, licenza MIT (facefinder.LICENZA).
// Dice solo DOVE c'e' un viso, non di chi e'.
#pragma once
#include <math.h>
#include <stdint.h>
#include <string.h>
#include <algorithm>
#include <vector>
__asm__(".section .rodata\n.balign 8\n.global facefinder\nfacefinder: .incbin \"facefinder\"\n.previous\n");
extern "C" const uint8_t facefinder[];
struct Viso { float x, y, s, q; };
static std::vector<float> vPred, vSoglia; static std::vector<int8_t> vCod;
static void visoPronto() {   // 468 alberi profondi 6: 63 confronti, 64 pesi, 1 soglia
  const uint8_t *p = facefinder + 8; int d, n; memcpy(&d, p, 4); memcpy(&n, p + 4, 4); p += 8; if (d != 6) n = 0;
  vCod.assign(n * 256, 0); vPred.resize(n * 64); vSoglia.resize(n);
  for (int i = 0; i < n; i++) { memcpy(&vCod[i * 256 + 4], p, 252); p += 252; memcpy(&vPred[i * 64], p, 256); p += 256; memcpy(&vSoglia[i], p, 4); p += 4; }
}
static float visoPunto(int r, int c, int s, const uint8_t *im, int w) {
  r *= 256; c *= 256; float o = 0; int n = vSoglia.size();
  for (int i = 0; i < n; i++) {
    const int8_t *t = &vCod[i * 256]; int k = 1;
    for (int j = 0; j < 6; j++) { const int8_t *q = t + 4 * k; k = 2 * k + (im[((r + q[0] * s) >> 8) * w + ((c + q[1] * s) >> 8)] <= im[((r + q[2] * s) >> 8) * w + ((c + q[3] * s) >> 8)]); }
    o += vPred[i * 64 + k - 64]; if (o <= vSoglia[i]) return -1;
  }
  return n ? o - vSoglia[n - 1] : -1;
}
static void visoCerca(const uint8_t *im, int w, int h, int smin, int smax, std::vector<Viso> &out) {
  for (float s = smin; s <= smax; s *= 1.1f) {
    int S = s, step = std::max(1, (int)(s * .1f)), off = S / 2 + 1;
    for (int r = off; r <= h - off; r += step) for (int c = off; c <= w - off; c += step) { float q = visoPunto(r, c, S, im, w); if (q > 0) out.push_back({(float)c, (float)r, (float)S, q}); }
  }
}
static std::vector<Viso> visoUnisci(std::vector<Viso> d) {   // tanti riquadri quasi uguali -> uno solo
  std::sort(d.begin(), d.end(), [](const Viso &a, const Viso &b) { return a.q > b.q; });
  std::vector<char> usato(d.size()); std::vector<Viso> r;
  for (size_t i = 0; i < d.size(); i++) if (!usato[i]) {
    Viso v{0, 0, 0, 0}; int n = 0;
    for (size_t j = i; j < d.size(); j++) { const Viso &a = d[i], &b = d[j];
      float ox = std::max(0.f, std::min(a.x + a.s / 2, b.x + b.s / 2) - std::max(a.x - a.s / 2, b.x - b.s / 2)), oy = std::max(0.f, std::min(a.y + a.s / 2, b.y + b.s / 2) - std::max(a.y - a.s / 2, b.y - b.s / 2));
      if (ox * oy > .2f * (a.s * a.s + b.s * b.s - ox * oy)) { usato[j] = 1; v.x += b.x; v.y += b.y; v.s += b.s; v.q += b.q; n++; } }
    v.x /= n; v.y /= n; v.s /= n; r.push_back(v);
  }
  return r;
}
