// Pappagallo: da voce registrata (16 kHz, -1..1) a vocina di Buddy (24 kHz). Vuoto = non ha parlato nessuno.
#pragma once
#include <algorithm>
#include <cmath>
#include <complex>
#include <vector>
namespace pappagallo {
typedef std::vector<float> Suono; typedef std::complex<float> C;
static void fft(std::vector<C> &a, bool inv) {
  int n = a.size(); for (int i = 1, j = 0; i < n; i++) { int b = n >> 1; for (; j & b; b >>= 1) j ^= b; j ^= b; if (i < j) std::swap(a[i], a[j]); }
  for (int l = 2; l <= n; l <<= 1) {
    C w = std::polar(1.0f, (inv ? 2 : -2) * (float)M_PI / l);
    for (int i = 0; i < n; i += l) { C q = 1; for (int k = 0; k < l / 2; k++) { C u = a[i + k], v = a[i + k + l / 2] * q; a[i + k] = u + v; a[i + k + l / 2] = u - v; q *= w; } }
  }
  if (inv) for (C &x : a) x /= n;
}
static float quant(std::vector<float> v, float q) { if (v.empty()) return 0; size_t i = std::min(v.size() - 1, (size_t)(q * v.size())); std::nth_element(v.begin(), v.begin() + i, v.end()); return v[i]; }
static std::vector<float> rms(const Suono &x, int h) { std::vector<float> e; for (size_t i = 0; i + h <= x.size(); i += h) { float s = 0; for (int j = 0; j < h; j++) s += x[i + j] * x[i + j]; e.push_back(sqrtf(s / h)); } return e; }

static Suono pulisci(const Suono &x) {   // toglie il fruscio di fondo
  const int N = 512, H = 128, B = N / 2 + 1; int F = x.size() < N ? 0 : (x.size() - N) / H + 1; if (F < 8) return {};
  std::vector<float> w(N), mag(F * B), noise(B); std::vector<C> sp(F * B), a(N);
  for (int i = 0; i < N; i++) w[i] = .5f - .5f * cosf(2 * M_PI * i / N);
  for (int f = 0; f < F; f++) { for (int i = 0; i < N; i++) a[i] = x[f * H + i] * w[i]; fft(a, false); for (int b = 0; b < B; b++) { sp[f * B + b] = a[b]; mag[f * B + b] = std::abs(a[b]); } }
  for (int b = 0; b < B; b++) { std::vector<float> c(F); for (int f = 0; f < F; f++) c[f] = mag[f * B + b]; noise[b] = quant(c, .15f) * 1.5f; }
  Suono y(x.size()); std::vector<float> g(B), last(B, .05f);
  for (int f = 0; f < F; f++) {
    for (int b = 0; b < B; b++) { float r = 1 - 2.0f * noise[b] / (mag[f * B + b] + 1e-9f); g[b] = b < 5 ? 0 : std::max(.04f, r); }
    for (int b = 0; b < B; b++) { float s = (g[std::max(0, b - 1)] + g[b] * 2 + g[std::min(B - 1, b + 1)]) / 4; last[b] = std::max(s, last[b] * .7f); a[b] = sp[f * B + b] * last[b]; }
    for (int b = 1; b < N / 2; b++) a[N - b] = std::conj(a[b]);
    a[0] = 0; a[N / 2] = 0; fft(a, true); for (int i = 0; i < N; i++) y[f * H + i] += a[i].real() * w[i] / 1.5f;
  }
  return y;
}
static float tono(const Suono &x) {   // altezza media della voce, Hz (0 = non trovata)
  std::vector<float> v; const int W = 640; auto e = rms(x, W); float top = quant(e, .9f);
  for (size_t f = 0; (f + 2) * W < x.size(); f++) {
    if (e[f] < top * .35f) continue; const float *p = &x[f * W]; float best = 0; int at = 0; std::vector<float> r(221);
    for (int L = 34; L <= 220; L++) { float a = 0, b = 1e-9f, c = 1e-9f; for (int i = 0; i < W; i += 2) { a += p[i] * p[i + L]; b += p[i] * p[i]; c += p[i + L] * p[i + L]; } r[L] = a / sqrtf(b * c); if (r[L] > best) { best = r[L]; at = L; } }
    if (best < .5f) continue;
    for (int L = 35; L < at; L++) if (r[L] > best * .88f && r[L] >= r[L - 1] && r[L] >= r[L + 1]) { at = L; break; }   // evita l'ottava sotto
    v.push_back(16000.0f / at);
  }
  return v.size() < 3 ? 0 : quant(v, .5f);
}
static Suono allunga(const Suono &x, float s) {   // cambia la durata senza cambiare il tono
  const int W = 480, H = W / 2, S = 130; Suono y; size_t n = x.size() * s; y.assign(n + W, 0); int prev = 0;
  std::vector<float> w(W); for (int i = 0; i < W; i++) w[i] = .5f - .5f * cosf(2 * M_PI * i / W);
  for (size_t o = 0; o + W < y.size(); o += H) {
    int c = o / s, best = c; float top = -1e9f;
    if (o) for (int k = -S; k <= S; k += 2) {
      int q = c + k, t = prev + H; if (q < 0 || q + W >= (int)x.size() || t + H >= (int)x.size()) continue;
      float a = 0, b = 1e-6f; for (int i = 0; i < H; i += 3) { a += x[q + i] * x[t + i]; b += x[q + i] * x[q + i]; } a /= sqrtf(b); if (a > top) { top = a; best = q; }
    }
    if (best + W >= (int)x.size()) break;
    for (int i = 0; i < W; i++) y[o + i] += x[best + i] * w[i];
    prev = best;
  }
  return y;
}
static Suono trasforma(Suono x, float *f0 = nullptr) {
  if (x.size() < 6400) return {};
  x.erase(x.begin(), x.begin() + 1600);   // schiocco di accensione del microfono
  float m = 0; for (float v : x) m += v; m /= x.size(); float lp = m; for (float &v : x) { lp += (v - lp) * .045f; v -= lp; }
  auto e0 = rms(x, 320); float fondo = quant(e0, .12f), forte = quant(e0, .93f);
  Suono y = pulisci(x); auto e = rms(y, 320); if (e.empty()) return {}; float top = quant(e, .97f);
  if (forte < fondo * 1.8f || top < .0009f) return {};
  int a = 0, b = e.size() - 1, n = 0; for (float v : e) n += v > top * .15f; if (n < 7) return {};
  while (a < b && e[a] < top * .1f) a++;
  while (b > a && e[b] < top * .1f) b--;
  a = std::max(0, a - 4); b = std::min((int)e.size() - 1, b + 6); y = Suono(y.begin() + a * 320, y.begin() + (b + 1) * 320);
  float p = tono(y); if (f0) *f0 = p;
  float r = std::min(1.9f, std::max(1.35f, 520 / (p > 0 ? p : 280))); Suono z = allunga(y, r / 1.08f), out; double q = 0; size_t i = 0;
  while (q + 1 < z.size()) { int k = q; float d = q - k, t = i++ / 24000.0f; out.push_back(z[k] * (1 - d) + z[k + 1] * d); q += r * 16 / 24 * (1 + .035f * sinf(2 * M_PI * 5.5f * t)); }
  // livella: sillabe piano e forte tutte udibili sull'altoparlantino
  float env = 0, mx = 1e-6f; for (float v : out) mx = std::max(mx, fabsf(v));
  for (float &v : out) { float u = fabsf(v); env += (u - env) * (u > env ? .02f : .0006f); v = v / powf(env + mx * .04f, .6f); }
  mx = 1e-6f; for (float v : out) mx = std::max(mx, fabsf(v));
  for (float &v : out) v = tanhf(2.4f * v / mx) / tanhf(2.4f) * .95f;
  return out;
}
}
