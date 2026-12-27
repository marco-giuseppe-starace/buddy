// ---------- Menu anni '80: cielo viola, sole a righe, griglia che scorre, tasti di vetro col bordo al neon ----------
// Il fondo e' largo tutto lo schermo (1280x800, anche dove il programma non disegna). Il testo e le icone stanno sopra:
// quando il programma "cancella" col nero o col colore dei tasti, disegno.cpp rimette il fondo (tft.dietro).
constexpr int RW = PH, RH = PW, ORIZ = 520;   // ORIZ = riga dell'orizzonte
static std::vector<uint32_t> cielo;           // scena a 8 bit per colore; dopo le RH righe, il pavimento con le righe accese
static std::vector<uint16_t> fondo, spento, acceso;   // adesso sullo schermo; pavimento senza e con le righe orizzontali
static bool retro; static uint8_t livello[RH];
bool risparmio();
static inline uint32_t rgb(float r, float g, float b) { return (uint32_t)constrain(r, 0.f, 255.f) << 16 | (uint32_t)constrain(g, 0.f, 255.f) << 8 | (uint32_t)constrain(b, 0.f, 255.f); }
static inline uint16_t punta(int r, int g, int b, int x, int y) {   // da 24 a 16 bit coi puntini, cosi' le sfumature non fanno gradini
  static const uint8_t P[16] = {0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5};
  int d = P[(y & 3) * 4 + (x & 3)];
  return min(255, r + d / 2) >> 3 << 11 | min(255, g + d / 4) >> 2 << 5 | min(255, b + d / 2) >> 3;
}
static inline uint16_t punta(uint32_t c, int x, int y) { return punta(c >> 16, c >> 8 & 255, c & 255, x, y); }
static float monte(int x, int k) {   // profilo delle montagne, alte ai lati e basse davanti al sole
  static const uint8_t H[] = {52, 96, 60, 128, 74, 112, 40, 62, 26, 0};
  float u = fabsf(x - 640) / 64.0f; u = 10 - u + k; if (u < 0) u = 0;
  int i = (int)u; float f = u - i; return i >= 9 ? 0 : H[i] + (H[i + 1] - H[i]) * f;
}
static void dipingi() {
  cielo.assign(RW * (RH + RH - ORIZ), 0);
  for (int y = 0; y < ORIZ; y++) {
    float t = (float)y / ORIZ, u = t * t, riga = y % 4 == 3 ? .84f : 1;
    float r = 14 + 60 * t + 130 * u * u, g = 4 + 12 * t + 34 * u * u * u, b = 40 + 80 * t + 26 * u;
    for (int x = 0; x < RW; x++) {
      float R = r, G = g, B = b, dx = x - 640, dy = y - 330, d = sqrtf(dx * dx + dy * dy);
      if (d < 236) {   // sole: giallo in alto, rosa in basso, tagliato da fasce sempre piu' larghe
        float v = (dy + 235) / 425, giu = dy + 40; bool taglio = giu > 0 && fmodf(giu, 34) < 4 + giu * .09f;
        if (!taglio) { float a = constrain(236 - d, 0.f, 1.f); R += (255 - R) * a; G += (225 - 190 * v - G) * a; B += (70 + 90 * v - B) * a; }
      } else { float a = expf(-(d - 236) / 70) * .55f; R += 220 * a; G += 50 * a; B += 120 * a; }
      float h = ORIZ - monte(x, 0) - y;
      if (h < 0) { float n = expf(h / 5); R = 16 + 60 * n; G = 6 + 220 * n; B = 48 + 200 * n; }
      cielo[y * RW + x] = rgb(R * riga, G * riga, B * riga);
    }
  }
  uint32_t s = 7; for (int i = 0; i < 170; i++) {   // stelle
    s = s * 1103515245 + 12345; int x = (s >> 8) % (RW - 2); s = s * 1103515245 + 12345; int y = (s >> 8) % 330; float dx = x - 640, dy = y - 330;
    if (dx * dx + dy * dy < 250 * 250) continue;
    uint32_t c = i % 3 ? 0xB8A8E8 : 0xFFFFFF; int k = i % 5 ? 1 : 2; for (int a = 0; a <= k; a++) for (int b = 0; b <= k; b++) cielo[(y + a) * RW + x + b] = c;
  }
  for (int y = ORIZ; y < RH; y++) {   // pavimento: righe che partono dal centro
    float d = y - ORIZ + 1, t = d / (RH - ORIZ), lontano = expf(-d / 26), riga = y % 4 == 3 ? .84f : 1;
    for (int x = 0; x < RW; x++) {
      float X = (x - 640) / d * 1.9f, q = fabsf(X - rintf(X)) * d / 1.9f, n = min(1.f, max(0.f, 2.2f - q) + .5f * expf(-q / 6)) * min(1.f, d * d / 3600);
      float R = 22 + 14 * t + 233 * lontano, G = 4 + 6 * t + 70 * lontano, B = 52 + 14 * t + 110 * lontano;
      R += 215 * n; G += 30 * n; B += 175 * n;
      cielo[y * RW + x] = rgb(R * riga, G * riga, B * riga);
      cielo[(y + RH - ORIZ) * RW + x] = rgb(255, 70 + 90 * n, 225);
    }
  }
}
static void retroLati(int y0 = 0, int y1 = RH) {   // le due fasce fuori dall'area del programma
  if (!retro || dark) return;
  int destra = volBar ? RW : marginX + tft.bw;
  for (int x = 0; x < RW; x++) {
    if (x == marginX) x = destra;
    if (x >= RW) break;
    uint16_t *d = fb + (flip ? PH - 1 - x : x) * stride; const uint16_t *s = &fondo[y0 * RW + x];
    for (int y = y0; y < y1; y++, s += RW) d[flip ? y : PW - 1 - y] = *s;
  }
}
void retroChiudi() {
  tft.dietro = nullptr; if (!retro) return;
  retro = false; volBar = 0;
  if (!dark) for (int x = 0; x < RW; x++) if (x < marginX || x >= marginX + tft.bw) memset(fb + (flip ? PH - 1 - x : x) * stride, 0, PW * 2);
}
void retroApri() {
  if (cielo.empty()) dipingi();
  spento.resize(RW * RH); acceso.resize(RW * RH);
  for (int y = 0; y < RH; y++) for (int x = 0; x < RW; x++) {
    int i = y * RW + x; spento[i] = punta(cielo[i], x, y);
    if (y >= ORIZ) acceso[i] = punta(cielo[i + (RH - ORIZ) * RW], x, y);
  }
}
// Una lastra di vetro scuro col neon attorno; (ix, iy) = centro dell'icona, che fa luce (ix < 0: nessuna)
void retroCarta(float cx, float cy, float w, float h, float r, uint16_t c, float ix, float iy) {
  const float FUORI = 1.5f * SC; float X = marginX + cx * SC, Y = cy * SC, W = w * SC, H = h * SC, q = r * SC;
  float cr = (c >> 11) * 8.2f, cg = (c >> 5 & 63) * 4.05f, cb = (c & 31) * 8.2f, mx = X + W / 2, my = Y + H / 2;
  float LX = marginX + ix * SC, LY = iy * SC, raggio = 30 * SC;
  static uint8_t luce[256]; for (int i = 0; i < 256; i++) luce[i] = 255 * expf(-i / 32.0f);   // i = distanza dal bordo in quarti di pixel
  for (int y = max(0, (int)(Y - FUORI)); y < min(RH, (int)(Y + H + FUORI)); y++) for (int x = max(0, (int)(X - FUORI)); x < min(RW, (int)(X + W + FUORI)); x++) {
    float dx = fabsf(x + .5f - mx) - W / 2 + q, dy = fabsf(y + .5f - my) - H / 2 + q;
    float d = dx > 0 && dy > 0 ? sqrtf(dx * dx + dy * dy) - q : max(dx, dy) - q;   // <0 dentro
    if (d > FUORI) continue;
    float n = luce[min(255, (int)(fabsf(d) * 4))] / 255.0f, v = d < 0 ? .19f : 1, k = d < 0 ? .5f * n : .75f * n;
    float tr = 0, tg = 0, tb = 0;
    if (d < 0) {
      float alto = 1 - (y - Y) / H; tr = 11 + 14 * alto; tg = 5 + 9 * alto; tb = 30 + 26 * alto;
      if (ix >= 0) { float a = x - LX, b = y - LY, z = 1 - (a * a + b * b) / (raggio * raggio); if (z > 0) k += z * z * .2f; }
    }
    int i = y * RW + x;
    for (int g = 0; g < (y >= ORIZ ? 2 : 1); g++) {
      uint32_t p = cielo[i + g * (RH - ORIZ) * RW]; float f = g && d < 0 ? .22f : v;
      (g ? acceso : spento)[i] = punta(min(255, (int)((p >> 16) * f + tr + cr * k)), min(255, (int)((p >> 8 & 255) * f + tg + cg * k)), min(255, (int)((p & 255) * f + tb + cb * k)), x, y);
    }
  }
}
static uint8_t quanto(int y, float fase) {   // quanto e' accesa la riga y del pavimento, 0-31
  float d = y - ORIZ + 1, z = 420 / d, passo = z / d, e = z + fase, q = fabsf(e - rintf(e)) / passo;   // q = distanza in pixel dalla riga piu' vicina
  float n = passo > .4f ? .3f : max(0.f, min(1.f, 2.4f - q)) + .35f * expf(-q / 7);
  return 31 * min(1.f, n) * min(1.f, .25f + d / 60);
}
static void riga(int y, uint8_t k, uint16_t *o) {   // mescola spento e acceso
  const uint16_t *a = &spento[y * RW], *b = &acceso[y * RW];
  for (int x = 0; x < RW; x++) {
    uint32_t p = (a[x] | a[x] << 16) & 0x07E0F81F, r = (b[x] | b[x] << 16) & 0x07E0F81F;
    p = (p + ((r - p) * k >> 5)) & 0x07E0F81F; o[x] = p | p >> 16;
  }
}
void retroPronto() {   // dopo aver messo le lastre: da qui in poi il fondo e' questo
  fondo = spento;
  for (int y = ORIZ; y < RH; y++) riga(y, livello[y] = quanto(y, 0), &fondo[y * RW]);
  tft.dietro = &fondo[marginX]; tft.passo = RW; retro = true; retroLati();
}
static void retroGiro() {   // la griglia scorre; si ferma a schermo spento e con la batteria bassa
  static uint32_t prima; static float fase; static const bool fermo = getenv("BUDDY_FERMO") || !funz("griglia"); uint32_t now = millis();
  if (!retro || dark || fermo || risparmio() || now - prima < 66) return;
  fase = fmodf(fase + min(now - prima, (uint32_t)200) * .00045f, 1.0f); prima = now;
  static uint16_t nuova[RW]; int y0 = RH, y1 = 0;
  for (int y = ORIZ; y < RH; y++) {
    uint8_t k = quanto(y, fase); if (k == livello[y]) continue;
    livello[y] = k; riga(y, k, nuova);
    uint16_t *f = &fondo[y * RW], *t = &tft.b16[y * tft.bw];
    for (int x = 0; x < tft.bw; x++) if (t[x] == f[x + marginX]) t[x] = nuova[x + marginX];   // dove c'e' scritto qualcosa non si tocca
    memcpy(f, nuova, sizeof nuova); y0 = min(y0, y); y1 = max(y1, y + 1);
  }
  if (y1 > y0) { dirty0 = min(dirty0, y0); dirty1 = max(dirty1, y1); retroLati(y0, y1); }
}
