// La voce di Buddy: versetti inventati al momento (sintesi, nessuna registrazione), dall'altoparlante del tablet.
#include <Arduino.h>
#include <Preferences.h>
#include "funzioni.h"
#include <atomic>
#include <dirent.h>
#include <fcntl.h>
#include <sys/ioctl.h>
#include <sys/soundcard.h>
#include <thread>
#include <unistd.h>
#include <string>
#include <vector>
#include "pappagallo.h"
#include "voce.h"
#include "cura.h"

static constexpr int SR = 24000;
static std::atomic<bool> busy{false}; static std::atomic<int> mouth{0};
static uint32_t lastEnd, rs = 1;
static float rnd() { rs ^= rs << 13; rs ^= rs >> 17; rs ^= rs << 5; return (rs >> 8) / 16777216.0f; }
static float rr(float a, float b) { return a + (b - a) * rnd(); }
static int pick(int n) { return min(n - 1, (int)(rnd() * n)); }

struct Res { float y1 = 0, y2 = 0; float run(float x, float f, float bw) { float r = expf(-PI * bw / SR), c = 2 * r * cosf(2 * PI * f / SR), g = (1 - r) * sqrtf(1 - 2 * r * cosf(4 * PI * f / SR) + r * r), y = g * x + c * y1 - r * r * y2; y2 = y1; y1 = y; return y; } };
struct V { float a, b, c; };
static V vowel(char v) {   // formanti alzate: gola piccola
  switch (v) { case 'a': return {1000, 1650, 3300}; case 'e': return {620, 2500, 3500}; case 'i': return {400, 3000, 3900}; case 'o': return {640, 1100, 3200}; case 'm': return {320, 1300, 2900}; default: return {430, 950, 3000}; }
}
struct Synth {
  std::vector<float> out; Res r1, r2, r3, n1; float ph = 0, vib = 0, lp = 0; V cur = vowel('a');
  // un suono: vocale v, tono da p0 a p1 (Hz), durata d, forza g, soffio br, tremolio wob
  void tone(char v, float p0, float p1, float d, float g = 1, float br = .04f, float wob = .015f, float att = .018f, float rel = .035f, float trill = 0) {
    V to = vowel(v); int n = d * SR;
    for (int i = 0; i < n; i++) {
      float t = (float)i / SR, q = (float)i / n, k = 1 - expf(-1.0f / (SR * .022f));
      cur.a += (to.a - cur.a) * k; cur.b += (to.b - cur.b) * k; cur.c += (to.c - cur.c) * k;
      vib += 6.5f / SR; float f = (p0 + (p1 - p0) * q) * (1 + wob * sinf(2 * PI * vib)); ph += f / SR; if (ph >= 1) ph -= 1;
      float gl = ph < .6f ? sinf(PI * ph / .6f) * sinf(PI * ph / .6f) * (1 + ph) - .45f : -.45f * (1 - (ph - .6f) / .4f) - .1f;   // corde vocali
      float x = gl - lp; lp = gl; x = x * 6 + (rnd() - .5f) * br * 4;
      float e = min(1.0f, t / att) * min(1.0f, (d - t) / rel); if (trill > 0) e *= .5f + .5f * sinf(2 * PI * trill * t) > .45f ? 1 : .12f;
      float s = r1.run(x, max(cur.a, f * 1.02f), 110) + .75f * r2.run(x, cur.b, 150) + .35f * r3.run(x, cur.c, 230);
      out.push_back(s * g * e);
    }
  }
  void noise(float f, float bw, float d, float g) { int n = d * SR; for (int i = 0; i < n; i++) { float q = (float)i / n; out.push_back(n1.run(rnd() * 2 - 1, f, bw) * g * sinf(PI * powf(q, .6f))); } }
  void gap(float d) { out.insert(out.end(), (size_t)(d * SR), 0.0f); }
  void cons(char c, float p) {
    switch (c) {
      case 'b': tone('m', p * .8f, p * .85f, .03f, .35f); noise(900, 700, .01f, 1); cur = vowel('u'); break;
      case 'p': gap(.035f); noise(1100, 900, .016f, 2.2f); cur = vowel('u'); break;
      case 't': gap(.03f); noise(4800, 1800, .018f, 1.8f); break;
      case 'k': gap(.032f); noise(2300, 900, .024f, 2); break;
      case 'd': tone('m', p * .85f, p * .9f, .02f, .3f); noise(3800, 1500, .009f, .9f); break;
      case 'g': tone('m', p * .8f, p * .9f, .022f, .3f); noise(2000, 800, .014f, 1); break;
      case 'm': tone('m', p * .92f, p, .07f, .6f, .02f, .01f, .012f, .004f); break;
      case 'n': cur = {330, 1900, 3200}; tone('m', p * .92f, p, .05f, .55f, .02f, .01f, .012f, .004f); break;
      case 'l': cur = {420, 1500, 3400}; tone('u', p * .95f, p, .04f, .6f, .02f, .01f, .012f, .004f); break;
      case 'c': gap(.02f); noise(3600, 1300, .055f, 1.7f); break;
      case 's': noise(5600, 1800, .07f, 1.3f); break;
      case 'h': noise(1500, 1300, .035f, 1.1f); break;
    }
  }
  void syl(const char *s, float p0, float p1, float d, float g = 1) { for (; s[1]; s++) if (!strchr("aeiou", *s)) cons(*s, p0); else { tone(*s, p0, p0, d * .45f, g); d *= .75f; } tone(*s, p0, p1, d, g); }
};

static void chatter(Synth &s, int n, bool ask) {   // parlottio, ogni volta diverso
  static const char C[] = "bbppttkkddgmmnllc", *const VV = "aaeioouu"; float p = rr(440, 540); bool twice = rnd() < .4f; char a[4] = "ba";
  for (int i = 0; i < n; i++) {
    if (!(twice && i % 2)) { a[0] = C[pick(17)]; a[1] = VV[pick(8)]; a[2] = 0; if (rnd() < .15f) { a[2] = "aiou"[pick(4)]; a[3] = 0; } }
    bool last = i == n - 1; float q = p * rr(.88f, 1.3f);
    s.syl(a, q, last ? q * (ask ? 1.6f : .72f) : q * rr(.9f, 1.15f), last ? rr(.2f, .32f) : rr(.075f, .14f)); if (rnd() < .22f) s.gap(rr(.04f, .1f));
  }
}
static void laugh(Synth &s, int n, float p) { char v = "aie"[pick(3)]; for (int i = 0; i < n; i++) { s.cons('h', p); s.tone(v, p * 1.12f, p * .86f, .085f, 1 - .4f * i / n, .12f); s.gap(.02f); p *= rr(.93f, 1.0f); } }

static std::vector<float> render(int k) {
  Synth s; float p = rr(440, 560);
  switch (k) {
    case V_EVVIVA: s.syl("ui", p, p * 2.1f, .42f); s.gap(.05f); rnd() < .5f ? laugh(s, 4, p * 1.5f) : s.syl("pa", p * 1.5f, p * 1.9f, .3f); break;
    case V_RISATA: laugh(s, 5 + pick(4), p * rr(1.2f, 1.6f)); break;
    case V_STUPORE: s.tone('u', p, p * 1.7f, .22f); s.tone('o', p * 1.7f, p * 1.1f, .4f, 1, .06f, .03f); break;
    case V_CARICA: { static const float N[] = {1, 1, 1, 1.33f, 1.68f, 1.33f, 2}; for (int i = 0; i < 7; i++) s.syl(i < 6 ? "ta" : "taa", p * N[i], p * N[i], i < 6 ? .085f : .4f); break; }
    case V_GNAM: for (int i = 0, n = 2 + pick(2); i < n; i++) { s.syl("ma", p * .9f, p * .7f, .13f); s.cons('m', p * .7f); s.gap(.06f); } s.tone('m', p * .9f, p * 1.3f, .16f, .7f); s.tone('m', p * 1.3f, p * .8f, .3f, .7f); break;
    case V_PERNACCHIA: s.tone('u', 125, 80, rr(.45f, .75f), 1.6f, 1.1f, .06f, .01f, .06f, rr(24, 30)); s.gap(.12f); laugh(s, 4, p * 1.5f); break;
    case V_CANTA: { static const float N[] = {1, 1.122f, 1.26f, 1.498f, 1.682f}; int j = pick(5); static const char *const L[] = {"la", "la", "pa", "du"}; for (int i = 0; i < 6; i++) { s.syl(L[pick(4)], p * N[j], p * N[j], i == 5 ? .4f : i % 3 ? .12f : .2f); j = constrain(j + pick(3) - 1, 0, 4); } break; }
    case V_STARNUTO: s.tone('e', p * .9f, p * 1.2f, .16f, .5f, .3f); s.gap(.1f); s.tone('e', p, p * 1.5f, .2f, .7f, .4f); s.gap(.14f); s.cons('c', p); s.syl("u", p * 1.9f, p * .8f, .28f, 1.2f); break;
    case V_UFFA: s.tone('u', p * .95f, p * .6f, .3f); s.noise(1800, 1500, .07f, .9f); s.tone('a', p * .75f, p * .5f, .4f, .8f, .15f); break;
    case V_BUSSA: s.gap(.12f); for (int i = 0; i < 3; i++) { s.noise(230, 160, .07f, 5); s.noise(620, 400, .03f, 1.2f); s.gap(.14f); } s.gap(.12f); break;   // toc toc toc
    case V_RONFA: s.noise(420, 260, .9f, 1.2f); s.gap(.25f); s.tone('u', p * .8f, p * .55f, .7f, .35f, .5f, .02f, .1f, .3f); break;
    case V_DOMANDA: chatter(s, 3 + pick(2), true); break;
    default: chatter(s, 4 + pick(5), false); if (rnd() < .3f) laugh(s, 3, p * 1.4f);
  }
  float m = 1e-6f; for (float x : s.out) m = max(m, fabsf(x));
  for (float &x : s.out) x = tanhf(1.5f * x / m) / tanhf(1.5f);    // piu' corpo per un altoparlantino
  return s.out;
}

// Voci pronte (vedi suono/voci): TT_NNN.raw, 24 kHz mono. Ogni volta un tono un po' diverso, a volte con risatina in coda.
static std::vector<std::string> bank[V_QUANTE]; static std::string recent[24];
static void loadBank() {
  static bool done = false; if (done) return; done = true;
  const char *d = getenv("BUDDY_VOCI"); std::string dir = d ? d : "/usr/local/share/buddy/voci";
  if (DIR *h = opendir(dir.c_str())) { while (dirent *e = readdir(h)) { int k; if (sscanf(e->d_name, "%2d_", &k) == 1 && k >= 0 && k < V_QUANTE) bank[k].push_back(dir + "/" + e->d_name); } closedir(h); }
}
static bool addClip(std::vector<float> &out, int k, float speed) {
  loadBank(); if (bank[k].empty()) return false;
  static int ri = 0; std::string p;
  for (int t = 0; t < 12; t++) { p = bank[k][pick(bank[k].size())]; bool used = false; for (auto &r : recent) used |= r == p; if (!used) break; }
  recent[ri++ % 24] = p;
  FILE *f = fopen(p.c_str(), "rb"); if (!f) return false;
  std::vector<int16_t> x; int16_t b[4096]; size_t n; while ((n = fread(b, 2, 4096, f)) > 0) x.insert(x.end(), b, b + n); fclose(f);
  for (float q = 0; q + 1 < x.size(); q += speed) { int i = q; float w = q - i; out.push_back((x[i] * (1 - w) + x[i + 1] * w) / 32768); }
  return true;
}
static std::vector<float> eco;
static std::vector<float> compose(int k, int level) {
  std::vector<float> w;
  if (k == V_ECO) { w = std::move(eco); eco.clear(); if (w.empty()) k = V_DOMANDA; else { if (rnd() < .35f) addClip(w, V_RISATA, 1); return w; } }
  if (k == V_PLIN) { Synth s; float p = 420 + 55 * level; s.syl("bi", p, p * 1.25f, .09f); float m = 1e-6f; for (float x : s.out) m = max(m, fabsf(x)); for (float &x : s.out) x *= .8f / m; return s.out; }
  float sp = rr(.95f, 1.12f);
  if (k >= V_FAME && k <= V_SVEGLIA) {   // frasi vere: tono quasi fisso, cosi' si capiscono; se chiede qualcosa prima bussa
    std::vector<float> v; if (!addClip(v, k, rr(.98f, 1.03f))) v = render(k);
    if (k <= V_GIOCA) w = render(V_BUSSA); w.insert(w.end(), v.begin(), v.end()); return w;
  }
  if (k == V_RONFA) { w = render(k); for (float &x : w) x *= .35f; return w; }
  if (!addClip(w, k, sp)) { w = render(k); if (k == V_PERNACCHIA) { addClip(w, V_RISATA, sp); } }
  else if ((k == V_PARLOTTA || k == V_DOMANDA || k == V_TOCCO || k == V_CANTA) && rnd() < .3f) addClip(w, V_RISATA, sp);
  return w;
}

static Preferences vp; static int vol = -1;   // 0 muto ... 10 massimo
int voceVolume() { if (vol < 0) { vp.begin("voce"); vol = constrain(vp.getInt("vol10", 8), 0, 10); } return vol; }
void voceImposta(int v) { voceVolume(); vol = constrain(v, 0, 10); vp.putInt("vol10", vol); }
bool voceGiro() { int v = voceVolume(); voceImposta(v < 3 ? 3 : v < 6 ? 6 : v < 10 ? 10 : 0); return vol; }
int bocca() { return mouth; }

static constexpr int V_NULLA = 1000;
static std::atomic<int> wanted{-1};   // chi viene toccato si interrompe e risponde subito
static void speak(int k) {
  int f = open("/dev/dsp", O_WRONLY | O_CLOEXEC); if (f < 0) return;
  int fmt = AFMT_S16_LE, ch = 1, r = SR, frag = 0x0008000a;   // 8 pezzi da 1 kB: la bocca resta a tempo
  ioctl(f, SNDCTL_DSP_SETFRAGMENT, &frag);
  if (!ioctl(f, SNDCTL_DSP_SETFMT, &fmt) && !ioctl(f, SNDCTL_DSP_CHANNELS, &ch) && !ioctl(f, SNDCTL_DSP_SPEED, &r))
    for (;;) {
      std::vector<float> w = compose(k, vol); w.insert(w.begin(), SR / 20, 0.0f); w.insert(w.end(), SR / 8, 0.0f);
      int16_t b[480]; bool ok = true;
      for (size_t i = 0; i < w.size() && wanted < 0; i += 480) {
        float m = 0, g = powf(vol / 10.0f, 1.7f) * 31000; for (int j = 0; j < 480; j++) { float x = i + j < w.size() ? w[i + j] : 0; m = max(m, fabsf(x)); b[j] = x * g; }
        mouth = (int)(m * 100); if (write(f, b, sizeof b) < 0) { ok = false; break; }
      }
      k = wanted.exchange(-1); if (k < 0 || k == V_NULLA || !ok) break;
    }
  ioctl(f, SNDCTL_DSP_SYNC, 0); close(f);
}
bool voce(int k, bool force) {
  uint32_t now = millis();
  if (notte()) return false;   // 23-8: silenzio assoluto
  if (!voceVolume() || (!force && (busy || (lastEnd && now - lastEnd < 2500)))) return false;
  if (busy.exchange(true)) { wanted = k; return true; }
  rs ^= now * 2654435761u; if (!rs) rs = 1;
  std::thread([k] { speak(k); wanted = -1; mouth = 0; lastEnd = millis(); busy = false; }).detach();
  return true;
}

static std::atomic<int> ears{0}, stato{0}; static std::atomic<bool> basta{false};
int ascoltoStato() { return stato; } int orecchio() { return ears; } void ascoltoFine() { basta = true; }
static void ascolta() {
  while (busy.exchange(true)) { wanted = V_NULLA; usleep(20000); }   // prima si zittisce lui
  std::vector<float> x; constexpr int R = 16000, MAX = R * 8;
  int f = open("/dev/dsp", O_RDONLY | O_CLOEXEC), fmt = AFMT_S16_LE, ch = 2, r = R, frag = 0x0010000a; bool ok = false;
  if (f >= 0) {
    ioctl(f, SNDCTL_DSP_SETFRAGMENT, &frag);
    ok = !ioctl(f, SNDCTL_DSP_SETFMT, &fmt) && !ioctl(f, SNDCTL_DSP_CHANNELS, &ch) && !ioctl(f, SNDCTL_DSP_SPEED, &r) && ch == 2 && r == R;
    int16_t b[512]; x.reserve(MAX);
    while (ok && !basta && (int)x.size() < MAX) {
      int n = read(f, b, sizeof b); if (n <= 0) break; float m = 0;
      for (int i = 0; i + 1 < n / 2; i += 2) { x.push_back(b[i] / 32768.0f); m += fabsf((float)b[i]); }
      if (x.size() > R / 8) { stato = 2; m /= n / 4; ears = constrain((int)(28 * log10f(1 + m / 40)), 0, 100); }
    }
    close(f);
  }
  ears = 0; stato = 3; wanted = -1; eco = pappagallo::trasforma(std::move(x));
  rs ^= (uint32_t)millis() * 2654435761u; if (!rs) rs = 1;
  if (wanted < 0) speak(V_ECO);
  wanted = -1; mouth = 0; lastEnd = millis(); stato = 0; busy = false;
}
bool ascoltoInizia() { static const bool on = funz("pappagallo"); if (!on || !voceVolume() || stato || notte()) return false; basta = false; stato = 1; std::thread(ascolta).detach(); return true; }

int voceProva(const char *in, const char *out) {   // buddy pappagallo in.raw (16 kHz) out.raw (24 kHz)
  FILE *f = fopen(in, "rb"); if (!f) return 1; std::vector<float> x; int16_t v; while (fread(&v, 2, 1, f) == 1) x.push_back(v / 32768.0f); fclose(f);
  uint32_t t = millis(); float p = 0; auto y = pappagallo::trasforma(x, &p); fprintf(stderr, "%.2f s -> %.2f s, tono %.0f Hz, calcolo %u ms\n", x.size() / 16000.0, y.size() / 24000.0, p, (unsigned)(millis() - t));
  if (!(f = fopen(out, "wb"))) return 1; for (float q : y) { v = q * 32000; fwrite(&v, 2, 1, f); } fclose(f); return 0;
}

int voceFile(const char *dir) {   // buddy voce cartella: salva i versi per ascoltarli e controllarli sul PC
  for (int k = 0; k < V_QUANTE; k++) for (int n = 0; n < 3; n++) {
    rs = 12345 + k * 7919 + n * 104729; std::vector<float> w = render(k); char p[300]; snprintf(p, sizeof p, "%s/%02d_%d.raw", dir, k, n);
    FILE *f = fopen(p, "wb"); if (!f) return 1; for (float x : w) { int16_t v = x * 26000; fwrite(&v, 2, 1, f); } fclose(f);
  }
  return 0;
}
