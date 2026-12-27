// ---------- Solo tablet: Buddy imita quello che si fa sul PC ----------
// Colori fissi oltre i 16 della faccia (vedi TFT_eSprite::extra)
enum { NERO = 16, BIANCO, GRIGIO, SCURO, ROSSO, VERDE, BLU, GIALLO, ARANCIO, VIOLA, CIANO, MARRONE, ROSA, CARTA };
static const uint16_t FISSI[16] = {0x0000, 0xFFFF, 0x8C71, 0x31A6, 0xF9A6, 0x3E6B, 0x3C9F, 0xFEA0, 0xFC80, 0xA2FF, 0x3F1F, 0x8A85, 0xFC79, 0xEF7D, 0, 0};
enum { A_ALTRO, A_WEB, A_GIOCO, A_CODICE, A_SCRITTURA, A_CONTI, A_SLIDE, A_CHAT, A_POSTA, A_VIDEO, A_GRAFICA, A_FILE, A_TERMINALE,
       A_STRUMENTI, A_CHIAMATA, A_IA, A_NEGOZIO, A_MUSICA, A_QUANTE };
static int aKind = -1, aActive; static String aName; static uint32_t aLast, aSince; static bool aNew;

void attLine(const char *s) {
  static const bool on = funz("programmi"); if (!on) return;
  int k, act, n = 0;
  if (sscanf(s, "W;%d;%d;%n", &k, &act, &n) != 2 || !n) return;
  if (k >= A_QUANTE) k = A_ALTRO;
  String name(s + n);
  if (k != aKind || name != aName) { aKind = k; aName = name; aSince = millis(); aNew = true; }
  aActive = act; aLast = millis();
}
bool attCambiata() { bool r = aNew; aNew = false; return r; }
bool attivita() {
  if (aKind >= 0 && millis() - aLast > 6000) { aKind = -1; aNew = true; }  // monitor chiuso
  return aKind >= 0 && (aActive || aKind == A_VIDEO || aKind == A_GIOCO || aKind == A_CHIAMATA);  // PC lasciato li': torna se stesso
}
bool attZitto() { return aKind == A_CHIAMATA; }
bool attGioco() { return aKind == A_GIOCO; }
uint32_t attDa() { return millis() - aSince; }
const String &attNome() { return aName; }
String attFrase() {
  static const char *const F[A_QUANTE] = {"Curiosa in ", "Naviga con ", "Gioca a ", "Programma con ", "Scrive con ", "Fa i conti con ",
    "Prepara slide con ", "Chatta su ", "Legge la posta su ", "Guarda ", "Disegna con ", "Riordina: ", "Smanetta con ",
    "Sistema ", "In chiamata su ", "Pensa con ", "Cerca giochi su ", "Ascolta "};
  return aKind < 0 ? String() : String(F[aKind]) + aName;
}

// Versetti: quando si apre un programma (non sempre) e ogni tanto mentre lo si usa. In chiamata sta zitto.
static int verso(int k) {
  static const int8_t T[A_QUANTE][3] = {{V_DOMANDA, V_STUPORE, V_PARLOTTA}, {V_PARLOTTA, V_DOMANDA, V_EVVIVA}, {V_CARICA, V_EVVIVA, V_RISATA}, {V_PARLOTTA, V_STARNUTO, V_CANTA},
    {V_PARLOTTA, V_CANTA, V_UFFA}, {V_UFFA, V_PARLOTTA, V_DOMANDA}, {V_PARLOTTA, V_CARICA, V_UFFA}, {V_PARLOTTA, V_RISATA, V_PARLOTTA}, {V_STUPORE, V_UFFA, V_PARLOTTA},
    {V_GNAM, V_EVVIVA, V_GNAM}, {V_CANTA, V_STUPORE, V_PARLOTTA}, {V_UFFA, V_CANTA, V_STARNUTO}, {V_PARLOTTA, V_RISATA, V_PARLOTTA}, {V_UFFA, V_PERNACCHIA, V_DOMANDA},
    {V_PARLOTTA, V_PARLOTTA, V_PARLOTTA}, {V_STUPORE, V_DOMANDA, V_EVVIVA}, {V_EVVIVA, V_STUPORE, V_CARICA}, {V_CANTA, V_CANTA, V_EVVIVA}};
  return random(7) == 0 ? (random(2) ? V_PERNACCHIA : V_RISATA) : T[k][random(3)];
}
static uint32_t wait_() { return random(20000, 50000); }
void attVoce(bool musica) {
  static const bool on = funz("chiacchiere"); if (!on) return;   // parla solo se toccato o se ha bisogno
  static uint32_t seen, next; static String lastName; uint32_t now = millis();
  static uint32_t used; bool fresh = aLast && now - aLast < 6000, use = fresh && (aActive || attivita()); static bool was;
  if (use || (fresh && !was)) used = now; was = fresh;
  if (curaTesto()[0]) { next = now + wait_(); return; }   // sta mangiando, dormendo...
  if (!use && vistaAssente() > 180000) { next = 0; return; }   // non c'e' nessuno: dorme zitto
  bool pc = fresh && now - used < 30 * 60000;   // PC fermo: chiacchiera ancora per mezz'ora, poi lascia in pace la stanza
  if (!pc || aKind == A_CHIAMATA) { next = 0; return; }
  bool calmo = musica || aKind == A_VIDEO || aKind == A_MUSICA; uint32_t wait = !use ? random(35000, 90000) : calmo ? random(30000, 75000) : random(15000, 45000);
  if (aKind >= 0 && aSince != seen && now - aSince > 700) {
    if (aName == lastName || voce(aKind == A_GIOCO ? (random(2) ? V_CARICA : V_EVVIVA) : verso(aKind)) || now - aSince > 5000) { seen = aSince; lastName = aName; next = now + wait; }
  } else if (!next) next = now + wait;
  else if ((int32_t)(now - next) > 0) { next = now + wait; voce(aKind < 0 ? (random(2) ? V_PARLOTTA : V_CANTA) : verso(aKind)); }
}

static void hand(float x, float y, float r = 11) { f.fillCircle(x, y, r + 3, 3); f.fillCircle(x, y, r + 1, 6); f.fillCircle(x, y, r, 12); f.fillCircle(x - r * .25f, y - r * .3f, r * .5f, 14); }
static void txt(const char *s, float x, float y, int font, int col) { f.setTextSize(1); f.setTextDatum(MC_DATUM); f.setTextColor(col); f.drawString(s, x, y, font); f.setTextDatum(TL_DATUM); }
static uint32_t hash(uint32_t n) { n ^= n << 13; n ^= n >> 17; n ^= n << 5; return n * 2654435761u >> 8; }

// Tastiera con due mani che battono: i tasti colpiti si accendono. fast 0-2
static void keyboard(float y, float t, int fast) {
  float rate = fast == 2 ? 9 : fast ? 3.2f : 0.7f;
  f.fillRoundRect(62, y, 196, 47, 7, SCURO); f.drawRoundRect(62, y, 196, 47, 7, GRIGIO);
  int hit[2]; float bob[2], hx[2], hy[2];
  for (int h = 0; h < 2; h++) {
    float p = t * rate + h * 0.5f; uint32_t n = (uint32_t)p; float q = p - n;
    int col = hash(n * 2 + h + 7) % 6 + h * 6, row = hash(n * 5 + h + 3) % 3, pc = hash((n - 1) * 2 + h + 7) % 6 + h * 6, pr = hash((n - 1) * 5 + h + 3) % 3;
    float m = min(1.0f, q * 3); m = m * m * (3 - 2 * m);
    hx[h] = 74 + 15.6f * (pc + (col - pc) * m); hy[h] = y + 10 + 11 * (pr + (row - pr) * m);
    bob[h] = q < 0.33f ? 7 * sinf(q * 3 * PI) : 0;
    hit[h] = q > 0.33f && q < 0.75f ? row * 12 + col : -1;
  }
  for (int r = 0; r < 3; r++) for (int c = 0; c < 12; c++) {
    int k = r * 12 + c; bool on = k == hit[0] || k == hit[1];
    f.fillRoundRect(68 + c * 15.6f, y + 5 + r * 11 + (on ? 1 : 0), 13, 9, 2, on ? 15 : GRIGIO);
  }
  f.fillRoundRect(115, y + 38, 90, 6, 2, GRIGIO);
  hand(hx[0], hy[0] + 8 - bob[0]); hand(hx[1], hy[1] + 8 - bob[1]);
}
static void floating(const char *const *W, int n, float t, int col) {   // scritte che salgono ai lati
  for (int i = 0; i < 4; i++) {
    float p = t * 0.32f + i * 0.25f, q = p - floorf(p); int k = ((int)p * 4 + i) % n;
    if (q > 0.93f) continue;
    txt(W[k], (i & 1 ? 282 : 38) + 8 * sinf(q * 7 + i), 128 - 112 * q, i & 2 ? 2 : 4, q > 0.7f ? SCURO : col);
  }
}
static void gamepad(float x, float y, float t, bool on) {
  float a = on ? sinf(t * 5) * 7 : sinf(t) * 2;     // inclinazione
  auto Y = [&](float dx) { return y + dx * a / 70; };
  f.fillCircle(x - 47, Y(-47) + 9, 23, SCURO); f.fillCircle(x + 47, Y(47) + 9, 23, SCURO);
  for (int i = -44; i <= 44; i += 4) f.fillRect(x + i - 2.5f, Y(i) - 17, 5, 34, SCURO);
  f.fillCircle(x - 47, Y(-47), 17, SCURO); f.fillCircle(x + 47, Y(47), 17, SCURO);
  f.fillRect(x - 58, Y(-50) - 1.5f, 15, 4, BIANCO); f.fillRect(x - 52.5f, Y(-50) - 7, 4, 15, BIANCO);
  static const int B[4] = {GIALLO, ROSSO, VERDE, BLU}; static const int8_t P[4][2] = {{0, -7}, {7, 0}, {0, 7}, {-7, 0}};
  int hit = on ? hash((uint32_t)(t * 6)) % 5 : 4;
  for (int i = 0; i < 4; i++) f.fillCircle(x + 50 + P[i][0], Y(50) + P[i][1], i == hit ? 4.6f : 3.2f, i == hit ? BIANCO : B[i]);
  for (int s = -1; s <= 1; s += 2) {
    float sx = x + s * 21, w = on ? 4 : 1;
    f.fillCircle(sx, Y(s * 21) + 9, 9, NERO); f.fillCircle(sx + w * sinf(t * 7 + s), Y(s * 21) + 9 + w * cosf(t * 5.3f + s), 6, GRIGIO);
  }
  f.fillCircle(x, y - 8, 4, on && fmodf(t, 1) < 0.5f ? CIANO : GRIGIO);
  hand(x - 72, Y(-70) + 12, 12); hand(x + 72, Y(70) + 12, 12);
}
static void envelope(float x, float y, float w, int c) {
  float h = w * 0.64f; f.fillRoundRect(x - w / 2, y - h / 2, w, h, 3, c);
  f.drawWideLine(x - w / 2 + 2, y - h / 2 + 2, x, y + h * .12f, 2, SCURO); f.drawWideLine(x + w / 2 - 2, y - h / 2 + 2, x, y + h * .12f, 2, SCURO);
}
static void bubble(float x, float y, float w, int c, int tail, float t) {
  f.fillRoundRect(x - w / 2, y - 11, w, 21, 9, c); f.fillTriangle(x + tail * w * .28f, y + 8, x + tail * w * .46f, y + 17, x + tail * w * .08f, y + 9, c);
  for (int i = -1; i <= 1; i++) f.fillCircle(x + i * 9, y - 1 - 2.5f * max(0.0f, sinf(t * 7 - i)), 2.4f, BIANCO);
}
static void gear(float x, float y, float r, float rot, int c) {
  for (int i = 0; i < 8; i++) { float a = rot + i * PI / 4; f.drawWideLine(x, y, x + r * cosf(a), y + r * sinf(a), r * .32f, c); }
  f.fillCircle(x, y, r * .74f, c); f.fillCircle(x, y, r * .32f, 0);
}

static void prop(int k, float t, int fast) {
  bool on = fast == 2;
  switch (k) {
    case A_WEB: {
      static const char *const W[] = {"www", "@", "?", "http", ".it", "#"};
      floating(W, 6, t, CIANO); keyboard(107, t, fast); break;
    }
    case A_CODICE: {
      static const char *const W[] = {"{ }", "</>", ";", "if", "( )", "0101", "=>"};
      floating(W, 7, t, VERDE); keyboard(107, t, fast); break;
    }
    case A_TERMINALE: {
      f.fillRoundRect(8, 26, 62, 74, 4, NERO); f.drawRoundRect(8, 26, 62, 74, 4, GRIGIO); f.fillRect(9, 27, 60, 7, GRIGIO);
      int rows = (int)(t * 2.5f) % 8;
      for (int i = 0; i < rows && i < 7; i++) f.fillRect(14, 39 + i * 8, 14 + hash((uint32_t)(t * 2.5f) / 8 * 9 + i) % 34, 3, VERDE);
      if (fmodf(t, .8f) < .4f) f.fillRect(14, 39 + min(rows, 6) * 8, 6, 5, BIANCO);
      txt(">_", 284, 62, 4, VERDE); keyboard(107, t, fast); break;
    }
    case A_GIOCO: {
      gamepad(160, 116 + 2 * sinf(t * 6), t, true);
      static const int C[4] = {GIALLO, ROSSO, VERDE, CIANO};
      for (int i = 0; i < 6; i++) {
        float p = t * .55f + i / 6.0f, q = p - floorf(p); int c = C[i % 4]; float x = (i & 1 ? 286 : 34) + 10 * sinf(i * 9 + q * 5), y = 150 - 135 * q, r = 7 * (1 - q * .5f);
        if (i % 3 == 0) { f.fillRect(x - r, y - 1.5f, 2 * r, 3, c); f.fillRect(x - 1.5f, y - r, 3, 2 * r, c); }
        else if (i % 3 == 1) f.drawCircle(x, y, r, c);
        else f.fillTriangle(x - r, y + r, x + r, y + r, x, y - r, c);
      }
      break;
    }
    case A_SCRITTURA: {
      f.fillRoundRect(96, 98, 128, 66, 3, CARTA);
      float p = fmodf(t * (on ? .55f : .22f), 4); int row = p; float q = p - row;
      for (int i = 0; i <= row; i++) { float w = i < row ? 100 - i * 13 % 30 : 100 * q; for (float x = 0; x < w; x += 5) f.drawWideLine(108 + x, 109 + i * 13 + 2 * sinf(x * .7f + i), 108 + min(x + 5, w), 109 + i * 13 + 2 * sinf((x + 5) * .7f + i), 2, BLU); }
      float x = 108 + 100 * q, y = 109 + row * 13 + 2 * sinf(100 * q * .7f + row);
      f.drawWideLine(x + 4, y - 6, x + 24, y - 34, 7, GIALLO); f.fillTriangle(x, y, x + 1, y - 9, x + 8, y - 4, MARRONE); f.fillCircle(x + 25, y - 35, 3.5f, ROSA);
      hand(x + 15, y - 14); hand(92, 142); break;
    }
    case A_CONTI: {
      f.fillRoundRect(92, 97, 136, 66, 3, CARTA);
      for (int i = 0; i < 6; i++) { float h = 14 + 34 * fabsf(sinf(t * .8f + i * 1.1f)); static const int C[6] = {VERDE, BLU, ARANCIO, ROSSO, VIOLA, CIANO}; f.fillRect(102 + i * 20, 155 - h, 14, h, C[i]); }
      f.fillRect(98, 155, 124, 2, SCURO);
      static const char *const W[] = {"+", "7", "%", "=", "3", "x"}; floating(W, 6, t, VERDE);
      hand(88, 138); hand(232, 138 - 8 * fabsf(sinf(t * 3))); break;
    }
    case A_SLIDE: {
      f.fillRoundRect(100, 96, 136, 62, 3, CARTA); f.fillRect(94, 93, 148, 4, GRIGIO);
      int s = (int)(t / 2.5f) % 3;
      if (s == 0) { f.fillCircle(140, 127, 21, BLU); f.fillTriangle(140, 127, 140, 106, 161, 127, ARANCIO); for (int i = 0; i < 3; i++) f.fillRect(174, 113 + i * 12, 50 - i * 9, 5, GRIGIO); }
      else if (s == 1) for (int i = 0; i < 4; i++) f.fillRect(116 + i * 28, 148 - 10 * (i + 1), 18, 10 * (i + 1), i == 3 ? VERDE : BLU);
      else { f.fillRect(116, 106, 80, 8, ROSSO); for (int i = 0; i < 3; i++) { f.fillCircle(119, 125 + i * 10, 2.5f, SCURO); f.fillRect(127, 123 + i * 10, 84 - i * 14, 4, GRIGIO); } }
      float px = 150 + 40 * sinf(t * 1.3f), py = 128 + 12 * cosf(t * 1.7f);
      f.drawWideLine(72, 150, px, py, 3, MARRONE); f.fillCircle(px, py, 2.5f, ROSSO); hand(70, 150); break;
    }
    case A_CHAT: {
      f.fillRoundRect(136, 96, 48, 72, 7, NERO); f.drawRoundRect(136, 96, 48, 72, 7, GRIGIO);
      for (int i = 0; i < 4; i++) f.fillRoundRect(i & 1 ? 156 : 141, 104 + i * 13, 23, 9, 4, i & 1 ? VERDE : GRIGIO);
      float q = fmodf(t * .5f, 1);
      bubble(56, 96 - 58 * q, 44, BLU, 1, t); q = fmodf(q + .5f, 1); bubble(264, 96 - 58 * q, 44, VERDE, -1, t + 1);
      hand(130, 140); hand(190, 138 + (on ? 4 * sinf(t * 16) : sinf(t * 3))); break;
    }
    case A_POSTA: {
      for (int i = 0; i < 3; i++) { float q = fmodf(t * .3f + i / 3.0f, 1); envelope(-30 + 380 * q, 34 + i * 34 + 9 * sinf(q * 12), 30, i == 1 ? CIANO : BIANCO); }
      envelope(160, 130, 84, CARTA); f.fillCircle(203, 105, 9, ROSSO); txt("1", 203, 105, 2, BIANCO);
      hand(112, 138 + 2 * sinf(t * 3)); hand(208, 138 - 2 * sinf(t * 3)); break;
    }
    case A_VIDEO: {
      for (int i = 0; i < 7; i++) f.fillTriangle(132 + i * 8, 112, 140 + i * 8, 112, 137 + i * 6.7f, 164, i & 1 ? BIANCO : ROSSO), f.fillTriangle(132 + i * 8, 112, 135 + i * 6.7f - 2, 164, 137 + i * 6.7f + 2, 164, i & 1 ? BIANCO : ROSSO);
      for (int i = 0; i < 9; i++) f.fillCircle(135 + i * 6.3f, 109 - (i % 3) * 3, 5, i & 1 ? CARTA : GIALLO);
      float q = fmodf(t * .45f, 1), m = q < .4f ? q / .4f : q < .6f ? 1 : (1 - q) / .4f; m = m * m * (3 - 2 * m);
      float hx = 206 - 32 * m, hy = 112 - 20 * m; if (q > .15f && q < .55f) f.fillCircle(hx - 9, hy - 7, 4.5f, GIALLO);
      hand(hx, hy); hand(118, 142);
      for (int s = 0; s < 2; s++) { float x = s ? 288 : 32; f.drawRoundRect(x - 20, 30, 40, 28, 3, ROSSO); f.fillTriangle(x - 6, 36, x - 6, 52, x + 9, 44, ROSSO); }
      break;
    }
    case A_GRAFICA: {
      static const int C[6] = {ROSSO, ARANCIO, GIALLO, VERDE, BLU, VIOLA};
      f.fillRoundRect(150, 96, 108, 66, 3, CARTA);
      float q = fmodf(t * .3f, 1), bx = 158, by = 134;
      for (float a = 0; a <= q; a += .01f) { bx = 160 + 88 * a; by = 136 + 14 * sinf(a * 13); f.fillCircle(bx, by, 5, C[(int)(a * 11.9f) % 6]); }
      f.fillEllipse(98, 138, 36, 21, MARRONE); f.fillCircle(112, 146, 6, 0);
      for (int i = 0; i < 6; i++) f.fillCircle(98 + 24 * cosf(i * .72f + 2.4f), 137 + 12 * sinf(i * .72f + 2.4f), 5, C[i]);
      f.drawWideLine(bx, by, bx + 22, by - 28, 4, GIALLO); f.fillCircle(bx + 1, by - 1, 4.5f, C[(int)(q * 11.9f) % 6]);
      hand(bx + 14, by - 16, 10); hand(66, 148); break;
    }
    case A_FILE: {
      for (int s = 0; s < 2; s++) { float x = s ? 246 : 74; f.fillRoundRect(x - 34, 104, 30, 14, 4, ARANCIO); f.fillRoundRect(x - 34, 111, 68, 48, 5, ARANCIO); }
      float p = t * .7f, q = p - floorf(p), x = 74 + 172 * q, y = 124 - 14 * sinf(q * PI); f.fillRect(x - 13, y - 17, 26, 34, CARTA); for (int i = 0; i < 4; i++) f.fillRect(x - 8, y - 10 + i * 6, 16 - i * 2, 2, GRIGIO);
      for (int s = 0; s < 2; s++) { float cx = s ? 246 : 74; f.fillRoundRect(cx - 34, 122, 68, 38, 5, GIALLO); }
      hand(x, y + 17); hand(160, 148); break;
    }
    case A_STRUMENTI: {
      gear(112, 130, 27, t * 1.2f, GRIGIO); gear(155, 139, 19, -t * 1.7f + .4f, ARANCIO);
      float a = -.7f + .45f * sinf(t * 4), x = 206, y = 146, ex = x + 40 * cosf(a - .9f), ey = y + 40 * sinf(a - .9f);
      f.drawWideLine(x, y, ex, ey, 9, CIANO); f.fillCircle(ex, ey, 11, CIANO); f.fillCircle(ex + 6 * cosf(a - .9f), ey + 6 * sinf(a - .9f), 5.5f, 0);
      hand(x, y); hand(74, 148); break;
    }
    case A_CHIAMATA: {
      for (float a = 0; a <= PI; a += .03f) f.fillCircle(160 + 88 * cosf(a), 50 - 42 * sinf(a), 3, SCURO);
      for (int s = -1; s <= 1; s += 2) f.fillRoundRect(160 + s * 90 - 9, 36, 18, 38, 7, GRIGIO);
      for (float a = 0; a <= 1; a += .04f) f.fillCircle(70 + 58 * a * a, 74 + 38 * a, 2.2f, GRIGIO);
      f.fillCircle(130, 112, 6, SCURO);
      for (int i = 0; i < 3; i++) { float q = fmodf(t * .8f + i / 3.0f, 1); f.drawArc(186, 108, 12 + 34 * q, 9 + 34 * q, 225, 315, q > .7f ? SCURO : VERDE, 0); }
      hand(120, 148 + 3 * sinf(t * 5)); hand(212, 142 + 7 * sinf(t * 3)); break;
    }
    case A_IA: {
      float g = .5f + .5f * sinf(t * 3), x = 160, y = 127;
      for (int i = 0; i < 9; i++) { float a = PI + i * PI / 8; f.drawWideLine(x + 21 * cosf(a), y + 21 * sinf(a), x + (25 + 6 * g) * cosf(a), y + (25 + 6 * g) * sinf(a), 3, GIALLO); }
      f.fillCircle(x, y, 16, GIALLO); f.fillCircle(x - 5, y - 5, 5, BIANCO); f.fillRect(x - 8, y + 12, 16, 8, GIALLO);
      for (int i = 0; i < 3; i++) f.fillRoundRect(x - 8, y + 20 + i * 5, 16, 4, 1, GRIGIO);
      for (int i = 0; i < 6; i++) { float q = fmodf(t * .5f + i / 6.0f, 1), r = 6 * sinf(q * PI), sx = (i & 1 ? 286 : 34) + (i % 3 - 1) * 14, sy = 30 + i * 41 % 100; f.fillRect(sx - r, sy - 1, 2 * r, 2, VIOLA); f.fillRect(sx - 1, sy - r, 2, 2 * r, VIOLA); }
      hand(120, 146); hand(200, 146); break;
    }
    case A_NEGOZIO: {
      static const int C[5] = {ROSSO, VERDE, BLU, VIOLA, ARANCIO};
      for (int i = 0; i < 6; i++) { int n = (int)floorf(t * .7f) + i; float x = 330 - 60 * (i + (t * .7f - floorf(t * .7f))) + 5; f.fillRoundRect(x - 22, 100, 44, 58, 4, C[n % 5 < 0 ? 0 : (1000 - (int)floorf(t * .7f) + i) % 5]); f.fillCircle(x, 122, 10, BIANCO); f.fillTriangle(x - 3, 116, x - 3, 128, x + 6, 122, SCURO); f.fillRect(x - 14, 143, 28, 4, BIANCO); }
      hand(160 + 34 * sinf(t * 1.4f), 146 - 4 * fabsf(sinf(t * 5))); break;
    }
    case A_MUSICA:
      headphones(0, 5 * sinf(t * 4), -8);
      for (int i = 0; i < 4; i++) { float q = fmodf(t * .35f + i * .25f, 1); note((i & 1 ? 280 : 14) + 7 * sinf(q * 9 + i), 156 - 130 * q, i & 1 ? VIOLA : CIANO); }
      break;
    default: {  // programma qualsiasi: lo studia con la lente
      f.fillRoundRect(98, 98, 124, 64, 5, CARTA); f.fillRoundRect(98, 98, 124, 12, 5, BLU); for (int i = 0; i < 3; i++) f.fillCircle(106 + i * 9, 104, 2.6f, i == 0 ? ROSSO : i == 1 ? GIALLO : VERDE);
      char c[2] = {aName.length() ? (char)toupper(aName[0]) : '?', 0}; txt(c, 126, 136, 4, BLU); for (int i = 0; i < 4; i++) f.fillRect(148, 118 + i * 10, 62 - i * 11, 4, GRIGIO);
      float x = 160 + 40 * sinf(t * 1.1f), y = 121 + 5 * sinf(t * 1.9f); f.drawWideLine(x + 11, y + 11, x + 27, y + 27, 6, MARRONE); f.fillCircle(x, y, 17, SCURO); f.fillCircle(x, y, 13.5f, CIANO); f.fillCircle(x - 5, y - 5, 4, BIANCO);
      hand(x + 25, y + 25);
    }
  }
}

void attivitaDraw(int y) {
  if (!f.created() || aKind < 0) return;
  uint32_t now = millis();
  float dt = min((now - last) / 1000.0f, 0.1f), t = now / 1000.0f; last = now;
  static const uint8_t COL[A_QUANTE][3] = {{0, 220, 255}, {0, 200, 255}, {255, 70, 90}, {60, 255, 140}, {90, 170, 255}, {40, 230, 120}, {255, 130, 50}, {40, 230, 150}, {120, 190, 255},
    {255, 70, 70}, {220, 100, 255}, {255, 190, 40}, {80, 255, 90}, {255, 160, 40}, {60, 220, 160}, {255, 210, 90}, {120, 130, 255}, {200, 90, 255}};
  float lx = 0, ly = 9, tilt = 0, lid = 0, smile = 0, open = 1;   // sguardo verso l'oggetto
  switch (aKind) {
    case A_GIOCO: lx = 14 * sinf(t * 3.1f) + random(-2, 3); ly = 5 + 5 * sinf(t * 4.3f); tilt = .35f; lid = .12f; break;
    case A_VIDEO: ly = -2; lid = 0; if (fmodf(t, 9) > 7) smile = 1; break;
    case A_CHIAMATA: ly = 0; lid = 0; smile = fmodf(t, 7) > 5 ? .8f : 0; lx = 5 * sinf(t); break;
    case A_CHAT: smile = fmodf(t, 5) > 3 ? .9f : 0; break;
    case A_IA: ly = -6 + 3 * sinf(t); lx = 16 * sinf(t * .7f); break;
    case A_MUSICA: ly = 4 * sinf(t * 4); smile = .7f; break;
    case A_FILE: lx = -26 + 52 * (t * .7f - floorf(t * .7f)); break;
    case A_NEGOZIO: lx = 26 * sinf(t * 1.4f); break;
    case A_ALTRO: lx = 28 * sinf(t * 1.1f); break;
    case A_SCRITTURA: lx = -20 + 40 * (fmodf(t * (aActive == 2 ? .55f : .22f), 1)); break;
    case A_GRAFICA: lx = 6 + 34 * fmodf(t * .3f, 1); break;
    default: { float r = fmodf(t, 1.6f) / 1.6f; lx = r < .8f ? -20 + 50 * r : 20 - 200 * (r - .8f); if (fmodf(t, 8) > 6.6f) ly = -3; }
  }
  float ox, oy; static uint32_t occhiata; uint32_t c = now % 9000;   // ogni tanto alza lo sguardo e ti guarda
  if (vistaVede(ox, oy) && (c < 2600 || now - occhiata < 300)) { lx = ox * 1.3f; ly = oy - 3; lid *= .4f; if (c < 2600) occhiata = now; }
  Shape g = {84, 80, lx, ly, lid, tilt, smile};
  if (now > nextBlink) { blinkAt = now; nextBlink = now + random(1800, 5000); }
  float q = (now - blinkAt) / 200.0f; if (q < 1) open = max(.06f, fabsf(1 - 2 * q));
  float k = 1 - expf(-dt * 12), *a = &s.w, *b = &g.w;
  for (int i = 0; i < 7; i++) a[i] += (b[i] - a[i]) * k;
  for (int i = 0; i < 3; i++) rgb[i] += (COL[aKind][i] - rgb[i]) * k * .6f;
  palette();
  f.fillSprite(0); f.extra(FISSI);
  float in = min(1.0f, attDa() / 350.0f), z = .60f;      // l'oggetto sale dal basso
  int cx = FACE_W / 2 + s.dx * z, cy = 47 + s.dy * z;
  f.shift = 9; eye(cx - 38, cy, z, open, 1); eye(cx + 38, cy, z, open, -1);
  int mx = FACE_W / 2 + s.dx * .4f;
  if (int b = bocca()) { f.fillEllipse(mx, 87, 11, 2 + b * .08f, 12); if (b > 35) f.fillEllipse(mx, 88, 7, b * .05f, 0); }   // sta parlando
  else if (aKind == A_CHIAMATA) { float m = 2 + 5 * fabsf(sinf(t * 6) * sinf(t * 1.7f)); f.fillEllipse(mx, 88, 9, m, 12); }
  else if (aKind == A_VIDEO) { float m = fmodf(t * .45f, 1); if (m > .35f && m < .6f) { f.fillEllipse(mx, 87, 9, 7, 12); f.fillEllipse(mx, 87, 6, 4, 0); } else f.fillRoundRect(mx - 7, 85 + 2 * sinf(t * 14), 14, 4, 2, 12); }
  else if (aKind == A_GIOCO) { f.fillRoundRect(mx - 10, 84, 20, 4, 2, 12); f.fillEllipse(mx + 6, 89, 4, 4, ROSA); }   // lingua fuori per la concentrazione
  else { f.fillEllipse(mx, 85, 10, 5, 12); f.fillEllipse(mx, 82, 12, 5, 0); }
  f.scanlines(FACE_H);
  f.shift = 18 + (1 - in) * (1 - in) * 90;
  prop(aKind, t, aActive);
  f.shift = 0;
  f.pushSprite(0, y, 0, 0, FACE_W, FACE_H);
}

// Pappagallo: orecchie dritte mentre ascolta, bocca a tempo mentre ripete
void ascoltoDraw(int y) {
  if (!f.created()) return;
  uint32_t now = millis(); float dt = min((now - last) / 1000.0f, 0.1f), t = now / 1000.0f; last = now;
  int st = ascoltoStato(); static float lev = 0; lev += ((st == 2 ? orecchio() : 0) - lev) * min(1.0f, dt * 14);
  const uint8_t C[2][3] = {{70, 230, 255}, {255, 200, 60}}, *c = C[st == 3];
  Shape g = {90, st == 3 ? 78.0f : 92.0f, st == 3 ? 4 * sinf(t * 9) : 3 * sinf(t * 2), st == 3 ? 3 * sinf(t * 11) : -2.0f, 0, 0, st == 3 ? .55f : 0};
  float ox, oy; if (vistaVede(ox, oy)) { g.dx += ox * .7f; g.dy += oy * .5f; }
  float k = 1 - expf(-dt * 12), *a = &s.w, *b = &g.w; for (int i = 0; i < 7; i++) a[i] += (b[i] - a[i]) * k;
  for (int i = 0; i < 3; i++) rgb[i] += (c[i] - rgb[i]) * k;
  palette(); f.fillSprite(0); f.extra(FISSI); f.shift = 12;
  float z = .72f, up = st == 3 ? 10 : 0; int cx = FACE_W / 2 + s.dx, cy = 62 + s.dy;
  for (int d = -1; d <= 1; d += 2) {   // orecchie: crescono con la voce che sente
    float ex = cx + d * (104 + lev * .1f), ey = cy - 4 + up, r = 21 + lev * .11f;
    f.fillEllipse(ex, ey, r * .8f + 3, r + 3, 6); f.fillEllipse(ex, ey, r * .8f, r, 12); f.fillEllipse(ex - d * 2, ey + 2, r * .45f, r * .62f, ROSA);
    if (st == 2) for (int i = 0; i < 3; i++) if (lev > 8 + i * 22) f.drawArc(ex + d * 6, ey, 32 + i * 8, 29 + i * 8, d > 0 ? 235 : 55, d > 0 ? 305 : 125, i == 2 ? ARANCIO : VERDE, 0);
  }
  eye(cx - 42, cy, z, 1, 1); eye(cx + 42, cy, z, 1, -1);
  if (int m = bocca()) { f.fillEllipse(cx, 112, 13, 2 + m * .09f, 12); if (m > 30) f.fillEllipse(cx, 113, 8, m * .055f, 0); } else f.fillEllipse(cx, 111, st == 3 ? 8 : 5, st == 3 ? 3 : 5, 12);
  f.scanlines(FACE_H);
  if (st == 2) { if (now % 900 < 600) f.fillCircle(76, 146, 6, ROSSO); txt("Ti ascolto...", 166, 146, 4, BIANCO); }
  else txt(st == 1 ? "Un attimo..." : "Ripeto!", 160, 146, 4, st == 1 ? GRIGIO : GIALLO);
  f.shift = 0;
  f.pushSprite(0, y, 0, 0, FACE_W, FACE_H);
}
