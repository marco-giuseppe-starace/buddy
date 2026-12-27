// ---------- Solo tablet: Buddy da accudire ----------
#include "cura.h"
#include "funzioni.h"
static bool cOn() { static const bool on = funz("cura"); return on; }
static int oraDa = 23, oraA = 8;
static bool oraNotte(int h) { return oraDa > oraA ? h >= oraDa || h < oraA : h >= oraDa && h < oraA; }
#include <Preferences.h>
#include <time.h>
#include <vector>
static float bis[C_QUANTI] = {55, 15, 30, 45}; static Preferences cp; static int nottePref = -1;
static int scena = -1, chiede = -1; static uint32_t scenaDa, chiedeDa, ultimoGesto, prossima, presenteA, festaDa; static int chieste; static bool cNuova, cVisibile;
static void cApri() { if (nottePref >= 0) return; cp.begin("cura"); nottePref = cp.getInt("notte", 1); oraDa = constrain(cp.getInt("da", 23), 0, 23); oraA = constrain(cp.getInt("a", 8), 0, 23); int v[4]; if (sscanf(cp.getString("bisogni", "").c_str(), "%d %d %d %d", v, v + 1, v + 2, v + 3) == 4) for (int i = 0; i < 4; i++) bis[i] = constrain(v[i], 0, 100); }
static void cSalva() { char b[40]; snprintf(b, sizeof b, "%d %d %d %d", (int)bis[0], (int)bis[1], (int)bis[2], (int)bis[3]); cp.putString("bisogni", b); }
bool notteAttiva() { cApri(); return nottePref; }
void notteCambia() { nottePref = !notteAttiva(); cp.putInt("notte", nottePref); cNuova = true; }
bool notte() {
  if (!notteAttiva()) return false;
  static const char *finta = getenv("BUDDY_ORA"); if (finta) { int h = atoi(finta); return oraNotte(h); }
  time_t t = time(nullptr); tm l; localtime_r(&t, &l); return l.tm_year > 124 && oraNotte(l.tm_hour);   // senza ora giusta non si fida
}
bool curaVista() { return cVisibile; }
bool curaNanna() { return notte() || scena == C_SONNO; }
bool curaCambiata() { bool r = cNuova; cNuova = false; return r; }
void curaPresenza() { presenteA = millis() | 1; }
void curaBisogno(int k, int v) { cApri(); if (k >= 0 && k < C_QUANTI) { bis[k] = constrain(v, 0, 100); prossima = 0; chieste = 0; } }

// --- bagnetto, palla, pappa ---
struct Macchia { float x, y, r, vita; }; static std::vector<Macchia> sporco, schiuma; static float dx0, dy0; static bool dGiu;
static float px_, py_, vx_, vy_; static int colpi; static uint32_t colpoA, mangiaDa; static int cibo;
static void cFine(bool bene) {
  if (scena < 0) return; if (bene) { festaDa = millis() | 1; voce(scena == C_FAME ? V_PIENO : scena == C_BAGNO ? V_PULITO : scena == C_SONNO ? V_SVEGLIA : V_GRAZIE, true); }
  scena = -1; cNuova = true; chieste = 0; prossima = millis() + 60000; cSalva();
}
void curaInizia(int k) {
  if (k < 0 || k >= C_QUANTI || !cOn() || notte()) return; cApri();
  uint32_t now = millis(); scena = k; scenaDa = ultimoGesto = now; chiede = -1; festaDa = 0; cNuova = true; curaPresenza();
  if (k == C_BAGNO) { sporco.clear(); schiuma.clear(); for (int i = 0; i < 13; i++) sporco.push_back({(float)random(72, 249), (float)random(22, 118), (float)random(7, 13), 1}); }
  if (k == C_GIOCO) { px_ = 160; py_ = 20; vx_ = random(2) ? 60 : -60; vy_ = 0; colpi = 0; colpoA = 0; }
  mangiaDa = 0; voce(k == C_SONNO ? V_RONFA : k == C_FAME ? V_EVVIVA : k == C_BAGNO ? V_STUPORE : V_CARICA, true);
}
void curaGiro(bool visibile) {
  static uint32_t prima, salvato; static bool eraNotte; cApri(); uint32_t now = millis(); cVisibile = visibile;
  if (!prima) prima = salvato = now;
  bool n = notte(); if (n != eraNotte) { eraNotte = n; cNuova = true; if (n) { scena = chiede = -1; } else { bis[C_SONNO] = 0; bis[C_FAME] = max(bis[C_FAME], 65.0f); prossima = now + 5000; chieste = 0; } }
  if (now - prima < 1000) return;
  float m = min((now - prima) / 60000.0f, 1.0f) * (visibile ? 1 : .4f); prima = now;     // minuti; a schermo spento il tempo va piano
  static const float ORE[C_QUANTI] = {2.5f, 5, 6, 2};                                    // da zero a cento in tante ore
  if (n) bis[C_SONNO] = max(0.0f, bis[C_SONNO] - m); else for (int i = 0; i < C_QUANTI; i++) if (scena != i) bis[i] = min(100.0f, bis[i] + m * 100 / 60 / ORE[i]);
  if (now - salvato > 600000) { salvato = now; cSalva(); }
}
static bool qualcuno() { float a, b; return vistaVede(a, b) || (presenteA && (int32_t)(millis() - presenteA) < 15 * 60000) || (attivita() && aActive); }
static void cChiede(uint32_t now) {
  if (chiede >= 0) { if (now - chiedeDa > 13000) { chiede = -1; cNuova = true; } return; }
  if (!cOn() || scena >= 0 || festaDa || notte() || attZitto() || (int32_t)(now - prossima) < 0) return;
  int k = 0; for (int i = 1; i < C_QUANTI; i++) if (bis[i] > bis[k]) k = i;
  if (bis[k] < 70) return;
  if (!qualcuno()) return;                                    // non bussa a una stanza vuota
  chiede = k; chiedeDa = now; cNuova = true; prossima = now + (++chieste < 3 ? 240000 : 900000); voce(V_FAME + k, true);
}
const char *curaTesto() {
  static const char *const R[] = {"Ho fame! Toccami", "Ho sonno! Toccami", "Fammi il bagnetto! Toccami", "Giochiamo? Toccami"}, *const S[] = {"Tocca la pappa", "Ssst... fa la nanna", "Strofina col dito!", "Tocca la palla!"};
  return notte() ? "" : festaDa ? "Grazie!" : scena >= 0 ? S[scena] : chiede >= 0 ? R[chiede] : "";
}
static void mangia(int c) { if (mangiaDa) return; cibo = c; mangiaDa = millis() | 1; ultimoGesto = mangiaDa; voce(V_GNAM, true); }
bool curaTocco(int x, int y) {
  curaPresenza(); if (!cOn()) return notte(); int m = toccoMargine();
  if (m >= 0) {
    if (m >= 24 && m < 204) { int k = (m - 24) / 45; if (scena == k) cFine(false); else curaInizia(k); }
    else if (m >= 206) notteCambia();
    return true;
  }
  if (notte()) return true;                         // di notte non si sveglia
  uint32_t now = millis(); ultimoGesto = now;
  if (chiede >= 0) { curaInizia(chiede); return true; }
  if (scena < 0) return festaDa;
  y -= 22;
  if (scena == C_FAME && y > 96) mangia(x < 115 ? 0 : x < 205 ? 1 : 2);
  if (scena == C_SONNO && now - scenaDa > 1500) { bool riposato = bis[C_SONNO] < 25; cFine(riposato); if (!riposato) voce(V_UFFA, true); }
  return true;
}

// --- disegno: i colori sono indici per la faccia, veri per la fascia a sinistra ---
template <class D> static void cIcona(D &d, bool veri, int k, float x, float y, float r, int fondo) {
  auto C = [&](int i) { return (uint32_t)(veri ? FISSI[i - 16] : i); }; uint32_t bg = veri ? (uint32_t)fondo : fondo;
  if (k == C_FAME) { d.fillCircle(x, y, r, C(MARRONE)); d.fillCircle(x, y, r * .84f, C(ARANCIO)); for (int i = 0; i < 5; i++) d.fillCircle(x + r * .5f * cosf(i * 1.4f + .4f), y + r * .5f * sinf(i * 1.4f + .4f), r * .15f, C(MARRONE)); }   // biscotto
  else if (k == C_SONNO) { d.fillCircle(x, y, r, C(GIALLO)); d.fillCircle(x + r * .5f, y - r * .25f, r * .82f, bg); }
  else if (k == C_BAGNO) {   // paperella
    d.fillEllipse(x + r * .1f, y + r * .45f, r, r * .55f, C(GIALLO)); d.fillCircle(x - r * .4f, y - r * .35f, r * .52f, C(GIALLO)); d.fillTriangle(x + r * .6f, y + r * .3f, x + r * 1.25f, y - r * .25f, x + r, y + r * .55f, C(GIALLO));
    d.fillTriangle(x - r * .82f, y - r * .5f, x - r * 1.3f, y - r * .2f, x - r * .8f, y - r * .1f, C(ARANCIO)); d.fillCircle(x - r * .5f, y - r * .45f, r * .12f, C(NERO));
  } else { d.fillCircle(x, y, r, C(ROSSO)); d.fillEllipse(x, y, r * .42f, r, C(BIANCO)); d.fillEllipse(x, y, r * .14f, r, C(BLU)); }
}
static void cFrutto(int c, float x, float y, float r) {
  if (r < 1) return;
  if (c == 0) { for (int i = -6; i <= 6; i++) { float a = i * .17f; f.fillCircle(x + r * 1.25f * sinf(a), y - r * .7f + r * 1.05f * cosf(a), r * (.42f - fabsf(i) * .035f), GIALLO); } f.fillCircle(x - r * 1.1f, y - r * .22f, r * .13f, MARRONE); f.fillCircle(x + r * 1.1f, y - r * .22f, r * .13f, MARRONE); }
  else if (c == 1) cIcona(f, false, C_FAME, x, y, r, 0);
  else { f.fillCircle(x - r * .35f, y, r * .75f, ROSSO); f.fillCircle(x + r * .35f, y, r * .75f, ROSSO); f.fillCircle(x - r * .45f, y - r * .3f, r * .18f, ROSA); f.drawWideLine(x, y - r * .5f, x + r * .15f, y - r * 1.1f, r * .16f, MARRONE); f.fillEllipse(x + r * .5f, y - r * .95f, r * .35f, r * .17f, VERDE); }
}
static float cMuso(Shape g, int R_, int G_, int B_, float z, float cx, float cy, bool chiusi = false) {   // occhi con lo stesso scivolamento della faccia
  uint32_t now = millis(); float dt = min((now - last) / 1000.0f, 0.1f); last = now; float open = 1;
  if (now > nextBlink) { blinkAt = now; nextBlink = now + random(1800, 5000); } float q = (now - blinkAt) / 200.0f; if (q < 1 && !chiusi) open = max(.06f, fabsf(1 - 2 * q));
  float k = 1 - expf(-dt * 12), *a = &s.w, *b = &g.w; for (int i = 0; i < 7; i++) a[i] += (b[i] - a[i]) * k;
  int c[3] = {R_, G_, B_}; for (int i = 0; i < 3; i++) rgb[i] += (c[i] - rgb[i]) * k * .6f;
  palette(); f.fillSprite(0); f.extra(FISSI); f.shift = 9;
  eye(cx - 63 * z + s.dx * z, cy + s.dy * z, z, open, 1); eye(cx + 63 * z + s.dx * z, cy + s.dy * z, z, open, -1); return dt;
}
static void cBocca(float x, float y, float r, bool triste = false) { if (int b = bocca()) { f.fillEllipse(x, y, r, 2 + b * r * .009f, 12); if (b > 35) f.fillEllipse(x, y + 1, r * .6f, b * r * .005f, 0); } else { f.fillEllipse(x, y, r, r * .5f, 12); f.fillEllipse(x, y + (triste ? 3 : -3), r * 1.15f, r * .5f, 0); } }
static void cCuori(float t, float q) { for (int i = 0; i < 5; i++) { float p = fmodf(t * .6f + i * .2f, 1), x = 30 + i * 65 + 6 * sinf(p * 8 + i), y = 150 - 140 * p, r = 6 * (1 - p * .5f) * min(1.0f, q * 3); f.fillCircle(x - r * .5f, y, r * .6f, ROSA); f.fillCircle(x + r * .5f, y, r * .6f, ROSA); f.fillTriangle(x - r, y + r * .2f, x + r, y + r * .2f, x, y + r * 1.3f, ROSA); } }

static void dChiede(uint32_t now, float t) {
  float q = (now - chiedeDa) / 1000.0f, z = .8f; bool sonno = chiede == C_SONNO;
  float colpo = 0; int n = -1; for (int g = 0; g < 2; g++) for (int i = 0; i < 3; i++) { float u = q - (g ? 6.5f : .12f) - i * .24f; if (u > -.1f && u < .24f) { colpo = u < 0 ? 1 + u * 10 : max(0.0f, 1 - u * 5); n = i; } }   // toc toc toc
  cMuso({84, sonno ? 40.0f : 84, 6 * sinf(t * 2), colpo * 5, sonno ? .35f : .1f, -.5f, 0}, sonno ? 90 : 255, sonno ? 140 : 190, sonno ? 255 : 70, z, 128 + colpo * random(-2, 3), 66);
  if (sonno) { float a = .5f + .5f * sinf(t * 2.5f); f.fillEllipse(128, 124, 9 + 4 * a, 3 + 11 * a, 12); f.fillEllipse(128, 124, 6 + 4 * a, max(1.0f, 11 * a - 2), 0); } else cBocca(128, 126, 13, true);
  f.scanlines(FACE_H);
  float p = min(1.0f, q * 3); f.fillCircle(222, 72, 4 * p, CARTA); f.fillCircle(234, 60, 7 * p, CARTA); f.fillCircle(270, 40, 34 * p, CARTA); cIcona(f, false, chiede, 270, 40 + 2 * sinf(t * 4), 19 * p, CARTA);
  if (n >= 0) { float r = 13 + 8 * colpo, x = 214 + n * 9, y = 132 - n * 6; for (int i = 0; i < 2; i++) f.drawCircle(x, y, r + 7 + i * 7 + (1 - colpo) * 12, BIANCO); hand(x, y, r); }   // il pugnetto contro il vetro
}
static void dPappa(uint32_t now, float t) {
  float q = mangiaDa ? max(0, (int32_t)(now - mangiaDa)) / 1000.0f : -1, X[3] = {70, 160, 250}; bool mastica = q > .45f; float ap = mastica ? .5f + .5f * sinf((q - .45f) * 17) : 0;
  float lx = q < 0 ? 18 * sinf(t * 1.6f) : 0, ly = q < 0 ? 10 : 6; cMuso({86, 82, lx, ly, 0, 0, mastica ? .7f : .15f}, 255, 190, 70, .6f, 160, 40);
  if (q >= 0) { float h = q < .45f ? 13 : 4 + 8 * ap; f.fillEllipse(160, 84, 15, h, 12); f.fillEllipse(160, 84, 11, max(1.0f, h - 3), 0); } else cBocca(160, 82, 11);
  f.scanlines(FACE_H); f.shift = 18; f.fillRoundRect(22, 146, 276, 10, 5, MARRONE);
  for (int i = 0; i < 3; i++) if (i != cibo || q < 0) cFrutto(i, X[i], 126 + 2 * sinf(t * 3 + i * 2), 16);
  if (q >= 0) { float u = min(1.0f, q / .45f), r = 16 - (mastica ? min(4.0f, floorf((q - .45f) / .37f)) * 4 : 0); cFrutto(cibo, X[cibo] + (160 - X[cibo]) * u, 126 + (80 - 126) * u - 24 * sinf(u * PI), r);
    if (mastica && q < 1.9f) for (int i = 0; i < 5; i++) { float w = fmodf(q * 2.6f + i * .2f, 1); f.fillCircle(160 + (i - 2) * 12 * w, 82 + 50 * w * w, 1.8f, MARRONE); }
    if (q > 2.1f) { mangiaDa = 0; bis[C_FAME] = max(0.0f, bis[C_FAME] - 34); if (bis[C_FAME] < 6) cFine(true); } }
}
static void dBagno(uint32_t now, float t, float dt_) {
  float x, y; bool giu = dito(x, y); y -= 31; giu = giu && x > -5 && x < 325 && y > -5 && y < 165;
  if (giu) {
    ultimoGesto = now; curaPresenza(); float m = dGiu ? hypotf(x - dx0, y - dy0) : 0; dx0 = x; dy0 = y;
    for (auto &p : sporco) if (p.vita > 0 && hypotf(p.x - x, p.y - y) < p.r + 20) p.vita -= min(m, 40.0f) / 70;
    static float strada = 0; strada += m; if (strada > 9) { strada = 0; if (schiuma.size() > 70) schiuma.erase(schiuma.begin()); schiuma.push_back({x + random(-14, 15), y + random(-12, 13), (float)random(4, 10), 1}); }
  }
  dGiu = giu; int resta = 0; for (auto &p : sporco) resta += p.vita > 0;
  cMuso({84, 80, giu ? constrain((x - 160) * .2f, -28.f, 28.f) : 6 * sinf(t), giu ? constrain((y - 70) * .12f, -9.f, 9.f) : 0, 0, 0, giu ? .75f : .2f}, 90, 210, 255, .85f, 160, 62); cBocca(160, 118, 12); f.scanlines(FACE_H);
  for (auto &p : sporco) if (p.vita > 0) { float r = p.r * (.45f + .55f * p.vita); f.fillCircle(p.x, p.y, r, MARRONE); f.fillCircle(p.x + r * .7f, p.y + r * .5f, r * .55f, MARRONE); f.fillCircle(p.x - r * .3f, p.y - r * .3f, r * .25f, ARANCIO); }
  for (auto &p : schiuma) { p.y -= dt_ * 5; p.vita -= dt_ * .12f; if (p.vita > 0) { float r = p.r * min(1.0f, p.vita * 2); f.fillCircle(p.x, p.y, r, BIANCO); f.fillCircle(p.x + r * .2f, p.y + r * .2f, r * .7f, CARTA); f.fillCircle(p.x - r * .35f, p.y - r * .35f, r * .22f, BIANCO); } }
  f.shift = 18; f.fillRoundRect(28, 138, 264, 40, 14, BIANCO); for (int i = 0; i < 14; i++) f.fillCircle(36 + i * 19, 138 + 2 * sinf(t * 2 + i), 11 + i * 7 % 4, i & 1 ? BIANCO : CARTA); cIcona(f, false, C_BAGNO, 268 + 6 * sinf(t), 122 + 2 * sinf(t * 2.4f), 12, 0); f.shift = 9;
  if (giu) { f.fillRoundRect(x - 17, y - 11, 34, 22, 6, GIALLO); for (int i = 0; i < 5; i++) f.fillCircle(x - 11 + i * 5.5f, y - 4 + i * 7 % 9, 1.8f, ARANCIO); }
  bis[C_BAGNO] = min(bis[C_BAGNO], resta * 100.0f / sporco.size()); if (!resta) { bis[C_BAGNO] = 0; cFine(true); }
}
static void dNanna(float t, bool lunga, float dt_) {
  float r = sinf(t * 1.5f); cMuso({84, 7, 0, 10 + 3 * r, 0, 0, 0}, 0, 90, 150, .8f, 160, 70, true);
  if (int b = bocca()) f.fillEllipse(160, 112, 5 + b * .04f, 2 + b * .06f, 9); else f.fillEllipse(160, 112, 5, 3 + r, 8);
  f.scanlines(FACE_H); f.shift = 0; cIcona(f, false, C_SONNO, 40, 30, 15, 0);
  for (int i = 0; i < 9; i++) { float a = .5f + .5f * sinf(t * 1.3f + i * 2.1f); f.fillCircle(80 + i * 53 % 230, 10 + i * 29 % 34, .6f + 1.1f * a, i % 3 ? BIANCO : GIALLO); }
  float y = 138 - 3 * r; f.fillRoundRect(16, y, 288, 70, 16, BLU); f.fillRoundRect(16, y, 288, 13, 6, CARTA); for (int i = 0; i < 15; i++) f.fillCircle(34 + i * 18, y + (i & 1 ? 34 : 23), 2.6f, GIALLO); f.shift = 9;
  for (int i = 0; i < 3; i++) { float q = fmodf(t * .28f + i / 3.0f, 1); f.setTextSize(1); f.setTextDatum(MC_DATUM); f.setTextColor(3 + 9 * (1 - q)); f.drawString("z", 226 + 44 * q + 5 * sinf(q * 9), 72 - 56 * q, q > .4f ? 4 : 2); } f.setTextDatum(TL_DATUM);
  if (!lunga) { bis[C_SONNO] = max(0.0f, bis[C_SONNO] - dt_ * .7f); static uint32_t ronfa = 0; if (millis() - ronfa > 9000) { ronfa = millis(); voce(V_RONFA); } if (bis[C_SONNO] <= 0) cFine(true); }
}
static void dPalla(uint32_t now, float t, float dt_) {
  float x, y; bool giu = dito(x, y); y -= 22; const float R = 17;
  if (giu && (!dGiu || hypotf(x - dx0, y - dy0) > 6) && hypotf(px_ - x, py_ - y) < R + 24 && now - colpoA > 220) {
    colpoA = ultimoGesto = now; curaPresenza(); colpi++; vy_ = -random(235, 285); vx_ = constrain((px_ - x) * 7 + random(-60, 61), -190.f, 190.f); bis[C_GIOCO] = max(0.0f, bis[C_GIOCO] - 12); cNuova = true; if (colpi % 3 == 1) voce(random(2) ? V_RISATA : V_EVVIVA, true);
  }
  dGiu = giu; dx0 = x; dy0 = y; vy_ += 420 * dt_; px_ += vx_ * dt_; py_ += vy_ * dt_;
  if (px_ < R) { px_ = R; vx_ = fabsf(vx_); } if (px_ > 320 - R) { px_ = 320 - R; vx_ = -fabsf(vx_); } if (py_ < R) { py_ = R; vy_ = fabsf(vy_) * .5f; } if (py_ > 170 - R) { py_ = 170 - R; vy_ = -fabsf(vy_) * .8f; vx_ *= .9f; if (fabsf(vy_) < 60) vy_ = -150; }
  bool wow = now - colpoA < 700 && colpi; cMuso({86, 86, constrain((px_ - 160) * .25f, -34.f, 34.f), constrain((py_ - 70) * .18f, -13.f, 13.f), 0, 0, wow ? .7f : 0}, 60, 255, 150, .8f, 160, 66); cBocca(160 + s.dx * .5f, 126, wow ? 16 : 11); f.scanlines(FACE_H); f.shift = 0;
  f.fillRect(0, 170, 320, 2, SCURO); float o = constrain(1 - (170 - py_) / 180, .2f, 1.f); f.fillEllipse(px_, 171, R * o, 2.5f, SCURO); cIcona(f, false, C_GIOCO, px_, py_, R, 0);
  char b[8]; snprintf(b, sizeof b, "%d", colpi); if (colpi) txt(b, 296, 18, 4, GIALLO);
  if (colpi >= 10) { bis[C_GIOCO] = 0; cFine(true); }
}
static uint32_t fatta; static bool era; static int firma;
static void cMargine() {   // la fascia a sinistra: icone, barrette e luna della notte
  static TFT_eSprite m(&tft); uint32_t now = millis();
  if (!m.created()) { m.setColorDepth(16); m.createSprite(32, 240); }
  int sg = scena * 7 + chiede * 41 + notte() * 1009 + notteAttiva() * 2003 + (chiede >= 0 ? now / 350 % 2 * 5003 : 0); if (era && sg == firma && now - fatta < 1500) return;
  fatta = now; firma = sg; era = true; m.fillSprite(0); bool n = notte();
  for (int i = 0; i < C_QUANTI; i++) {
    float y = 24 + i * 45; bool acceso = scena == i || (chiede == i && now / 350 % 2); uint16_t fondo = acceso ? 0x0451 : 0x18E3; int bene = 100 - (int)bis[i];
    m.fillRoundRect(1, y, 30, 42, 6, fondo); m.drawRoundRect(1, y, 30, 42, 6, n ? 0x39C7 : acceso ? TFT_WHITE : bene < 30 ? TFT_RED : 0x5AEB); cIcona(m, true, i, 16, y + 17, i == C_BAGNO ? 9 : 10, fondo);
    m.fillRoundRect(5, y + 34, 22, 4, 2, 0x39C7); if (bene > 5) m.fillRoundRect(5, y + 34, 22 * bene / 100.0f, 4, 2, bene < 30 ? TFT_RED : bene < 60 ? TFT_ORANGE : TFT_GREEN);
  }
  bool on = notteAttiva(); m.drawRoundRect(1, 206, 30, 30, 6, on ? 0x5C9F : 0x39C7); m.setTextDatum(MC_DATUM); m.setTextColor(on ? 0xBDFF : 0x7BEF);
  m.fillCircle(16, 215, 6, on ? 0x9E7F : 0x5AEB); m.fillCircle(19, 213, 5, TFT_BLACK); char o[8]; snprintf(o, sizeof o, "%d-%d", oraDa, oraA); m.drawString(on ? o : "no", 16, 229, 1);
  margine((uint16_t *)m.getPointer(), m.bw, m.bh, true);
}
void curaTogliMargine() { era = false; margine(nullptr, 0, 0, false); }
bool curaDraw(int y) {
  if (!f.created()) return false;
  static uint32_t prima; uint32_t now = millis(); float dt_ = min((now - prima) / 1000.0f, .1f), t = now / 1000.0f; prima = now;
  if (scena >= 0 && scena != C_SONNO && (int32_t)(now - ultimoGesto) > 25000) cFine(false);                 // lasciato li': torna alle sue cose
  if (festaDa && (int32_t)(now - festaDa) > 3200) { festaDa = 0; cNuova = true; }
  cChiede(now); if (cOn()) cMargine();
  if (notte()) dNanna(t, true, dt_);
  else if (scena == C_FAME) dPappa(now, t); else if (scena == C_BAGNO) dBagno(now, t, dt_); else if (scena == C_SONNO) dNanna(t, false, dt_); else if (scena == C_GIOCO) dPalla(now, t, dt_);
  else if (festaDa) { cMuso({88, 82, 0, -5 * fabsf(sinf(t * 7)), 0, 0, 1}, 255, 110, 170, .85f, 160, 66); cBocca(160, 122, 16); f.scanlines(FACE_H); cCuori(t, max(0, (int32_t)(now - festaDa)) / 1000.0f); }
  else if (chiede >= 0) dChiede(now, t);
  else return false;
  f.shift = 0; f.pushSprite(0, y, 0, 0, FACE_W, FACE_H); return true;
}
