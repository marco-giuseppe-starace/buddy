// ---------- Scrivania: ora, meteo, notizie, stato del PC e della rete (al posto del Reattore) ----------
// Meteo (Open-Meteo) e notizie di videogiochi (Multiplayer.it) li scarica il tablet da solo, e soltanto mentre questa pagina e' aperta.
#include <mutex>
extern char lastLine[]; extern bool online;
void retroCarta(float cx, float cy, float w, float h, float r, uint16_t c, float ix, float iy);
constexpr uint16_t ROSA = 0xFA99, CELESTE = 0x2F5F, GIALLO = 0xFF29, VERDE = 0x3FF1, VIOLA = 0xB37F, GRIGIO = 0xBDD9, SCURO = 0x3126;
struct Notizia { std::string t; };
static struct { std::mutex m; bool meteo = false, errMeteo = false, errNews = false; float gradi = 0, vento = 0, max[2] = {}, min[2] = {}; int umido = 0, cod = 0, giorno = 1, ping = -1; std::vector<Notizia> news; uint32_t cambio = 0; } SC_;
static std::atomic<uint32_t> scVista{0};   // ultima volta che la pagina era sullo schermo
static std::string citta; static float scLat, scLon;
static int notizia; static uint32_t notiziaDa; static float storia[60]; static int storiaN;

static const struct { const char *nome, *url; } FONTI[] = {{"NOTIZIE SPENTE", ""}, {"VIDEOGIOCHI - MULTIPLAYER.IT", "https://multiplayer.it/feed/rss/news/"}, {"DAL MONDO - ANSA", "https://www.ansa.it/sito/notizie/mondo/mondo_rss.xml"},
  {"LAZIO - ANSA", "https://www.ansa.it/lazio/notizie/lazio_rss.xml"}, {"TECNOLOGIA - ANSA", "https://www.ansa.it/sito/notizie/tecnologia/tecnologia_rss.xml"}, {"SPORT - ANSA", "https://www.ansa.it/sito/notizie/sport/sport_rss.xml"}};
static int fonte() { static const int f = constrain(funz("notizie"), 0, 5); return f; }

static std::string leggiDa(const std::string &cmd) {
  std::string r; char b[4096]; size_t n; FILE *f = popen(cmd.c_str(), "r"); if (!f) return r;
  while ((n = fread(b, 1, sizeof b, f)) > 0) if (r.size() < 400000) r.append(b, n);
  pclose(f); return r;
}
static std::string semplice(const std::string &s) {   // solo lettere che i caratteri dello schermo hanno
  static const char *K[][2] = {{"à", "a'"}, {"è", "e'"}, {"é", "e'"}, {"ì", "i'"}, {"ò", "o'"}, {"ù", "u'"}, {"À", "A'"}, {"È", "E'"}, {"É", "E'"}, {"Ì", "I'"}, {"Ò", "O'"}, {"Ù", "U'"}, {"’", "'"}, {"‘", "'"}, {"“", "\""}, {"”", "\""}, {"«", "\""}, {"»", "\""}, {"–", "-"}, {"—", "-"}, {"…", "..."}, {"€", "euro"},
    {"ç", "c"}, {"ñ", "n"}, {"ö", "o"}, {"ü", "u"}, {"ä", "a"}, {"á", "a"}, {"í", "i"}, {"ó", "o"}, {"ú", "u"}, {"ã", "a"}, {"ô", "o"}, {"ê", "e"}, {"š", "s"}, {"č", "c"}, {"ć", "c"}, {"ž", "z"}, {"&quot;", "\""}, {"&#39;", "'"}, {"&apos;", "'"}, {"&lt;", "<"}, {"&gt;", ">"}, {"&amp;", "&"}, {"\xC2\xA0", " "}};
  std::string o;
  for (size_t i = 0; i < s.size() && o.size() < 220;) {
    bool ok = false; for (auto &k : K) { size_t l = strlen(k[0]); if (!s.compare(i, l, k[0])) { o += k[1]; i += l; ok = true; break; } }
    if (ok) continue;
    unsigned char c = s[i++]; if (c >= 32 && c < 127) { if (c != ' ' || (o.size() && o.back() != ' ')) o += c; } else if (c < 32 && o.size() && o.back() != ' ') o += ' ';
  }
  while (o.size() && o.back() == ' ') o.pop_back();
  return o;
}
static bool numero(const std::string &s, size_t da, const char *chiave, int quale, float &v) {   // quale = posto nella lista
  std::string k = std::string("\"") + chiave + "\":"; size_t p = s.find(k, da); if (p == std::string::npos) return false;
  p += k.size(); if (p < s.size() && s[p] == '[') p++;
  while (quale--) { p = s.find(',', p); if (p == std::string::npos) return false; p++; }
  char *e; float x = strtof(s.c_str() + p, &e); if (e == s.c_str() + p) return false; v = x; return true;
}
static bool leggiMeteo() {
  char u[420]; snprintf(u, sizeof u, "timeout 20 wget -T 10 -qO- 'https://api.open-meteo.com/v1/forecast?latitude=%.2f&longitude=%.2f&current=temperature_2m,relative_humidity_2m,weather_code,wind_speed_10m,is_day&daily=temperature_2m_max,temperature_2m_min&timezone=Europe%%2FRome&forecast_days=2' 2>/dev/null", scLat, scLon);
  std::string s = leggiDa(env("BUDDY_METEO", u)); size_t c = s.find("\"current\":{"), d = s.find("\"daily\":{"); if (c == std::string::npos || d == std::string::npos) return false;
  float g, h, k, w, z, a[2], b[2];
  if (!numero(s, c, "temperature_2m", 0, g) || !numero(s, c, "relative_humidity_2m", 0, h) || !numero(s, c, "weather_code", 0, k) || !numero(s, c, "wind_speed_10m", 0, w) || !numero(s, c, "is_day", 0, z)) return false;
  for (int i = 0; i < 2; i++) if (!numero(s, d, "temperature_2m_max", i, a[i]) || !numero(s, d, "temperature_2m_min", i, b[i])) return false;
  std::lock_guard<std::mutex> l(SC_.m); SC_.meteo = true; SC_.gradi = g; SC_.umido = h; SC_.cod = k; SC_.vento = w; SC_.giorno = z; for (int i = 0; i < 2; i++) SC_.max[i] = a[i], SC_.min[i] = b[i];
  return true;
}
static bool leggiNews() {
  std::string s = leggiDa(env("BUDDY_NOTIZIE", (std::string("timeout 20 wget -T 10 -qO- ") + FONTI[fonte()].url + " 2>/dev/null").c_str())); std::vector<Notizia> v; size_t p = 0;
  while (v.size() < 15 && (p = s.find("<item>", p)) != std::string::npos) {
    size_t a = s.find("<title>", p), b = s.find("</title>", p); p += 6; if (a == std::string::npos || b == std::string::npos || b < a) break;
    std::string t = s.substr(a + 7, b - a - 7); if (!t.compare(0, 9, "<![CDATA[")) { t = t.substr(9); size_t e = t.find("]]>"); if (e != std::string::npos) t.resize(e); }
    t = semplice(t); if (t.size() > 3) v.push_back({t});
  }
  if (v.empty()) return false;
  std::lock_guard<std::mutex> l(SC_.m); SC_.news.swap(v); return true;
}
static void scrivaniaThread() {
  uint32_t meteo = 0, news = 0, ping = 0;   // quando rifarli
  for (;; usleep(300000)) {
    uint32_t v = scVista, now = millis(); if (!v || (int32_t)(now - v) > 3000) continue;
    if ((int32_t)(now - meteo) >= 0) { bool ok = leggiMeteo(); meteo = millis() + (ok ? 900000 : 30000); std::lock_guard<std::mutex> l(SC_.m); SC_.errMeteo = !ok; SC_.cambio++; }
    if (fonte() && (int32_t)(now - news) >= 0) { bool ok = leggiNews(); news = millis() + (ok ? 600000 : 30000); std::lock_guard<std::mutex> l(SC_.m); SC_.errNews = !ok; SC_.cambio++; }
    if ((int32_t)(now - ping) >= 0) {
      std::string s = leggiDa(env("BUDDY_PING", "ping -c 1 -W 2 1.1.1.1 2>/dev/null")); size_t p = s.find("time="); int k = p == std::string::npos ? -1 : (int)lrintf(atof(s.c_str() + p + 5));
      ping = millis() + 10000; std::lock_guard<std::mutex> l(SC_.m); SC_.ping = k;
    }
  }
}
static const char *cielo_(int c) {
  return c == 0 ? "Sereno" : c == 1 ? "Quasi sereno" : c == 2 ? "Variabile" : c == 3 ? "Coperto" : c <= 48 ? "Nebbia" : c <= 57 ? "Pioviggine" : c <= 67 ? "Pioggia" : c <= 77 ? "Neve" : c <= 82 ? "Rovesci" : c <= 86 ? "Neve" : "Temporale";
}
static void nuvola(float x, float y, float k, uint16_t c) { tft.fillCircle(x - 9 * k, y + 2 * k, 6 * k, c); tft.fillCircle(x, y - 3 * k, 9 * k, c); tft.fillCircle(x + 10 * k, y + 2 * k, 6.5f * k, c); tft.fillRoundRect(x - 14 * k, y + 1 * k, 30 * k, 8 * k, 4 * k, c); }
static void disegnaMeteo(int c, bool giorno, float x, float y) {
  bool coperto = c >= 3; if (!coperto) {
    if (giorno) { tft.fillCircle(x, y, 9, GIALLO); for (int a = 0; a < 360; a += 45) { float s = sinf(a * DEG_TO_RAD), k = cosf(a * DEG_TO_RAD); tft.drawWideLine(x + 12 * s, y + 12 * k, x + 16 * s, y + 16 * k, 2.2f, GIALLO); } }
    else { tft.fillCircle(x, y, 13, GIALLO); tft.fillCircle(x + 6, y - 4, 11, 0); }
    if (c) nuvola(x + 5, y + 8, .75f, 0xDEFB);
    return;
  }
  nuvola(x, y - 3, 1.1f, c == 3 ? 0xDEFB : c >= 95 ? 0x7BF1 : GRIGIO);
  if (c >= 45 && c <= 48) for (int i = 0; i < 2; i++) tft.fillRoundRect(x - 13 + i * 4, y + 9 + i * 5, 24, 2, 1, 0xDEFB);
  else if ((c >= 71 && c <= 77) || c == 85 || c == 86) for (int i = 0; i < 3; i++) tft.fillCircle(x - 9 + i * 9, y + 11 + (i & 1) * 4, 1.8f, TFT_WHITE);
  else if (c >= 95) { tft.fillTriangle(x + 2, y + 4, x - 6, y + 13, x + 1, y + 13, GIALLO); tft.fillTriangle(x - 1, y + 19, x + 6, y + 10, x - 1, y + 10, GIALLO); }
  else if (c > 48) for (int i = 0; i < 3; i++) tft.drawWideLine(x - 8 + i * 9, y + 9, x - 11 + i * 9, y + 16, 2, CELESTE);
}
static void testo(const std::string &s, float x, float y, int font, uint16_t c, int datum = TL_DATUM) { tft.setTextDatum(datum); tft.setTextColor(c); tft.drawString(String(s.c_str()), x, y, font); }
static void sbarra(float x, float y, float w, float p, uint16_t c) { p = constrain(p, 0.f, 100.f); tft.fillRoundRect(x, y, w, 5, 2.5f, SCURO); if (p > 1) tft.fillRoundRect(x, y, max(5.f, w * p / 100), 5, 2.5f, c); }
static uint16_t tinta(float p) { return p >= 85 ? 0xFA2B : p >= 65 ? 0xFCA8 : VERDE; }
static std::string campo(const char *nome) {   // valore di "D:nome=..." nell'ultima riga del PC
  std::string k = std::string(";D:") + nome + "="; const char *p = strstr(lastLine, k.c_str()); if (!p) return "";
  p += k.size(); return std::string(p, strcspn(p, ";\r\n"));
}
static float byteS(const std::string &s) { float v = atof(s.c_str()); return s.find("MB") != std::string::npos ? v * 1000 : v; }   // in KB/s
// Musica: titolo e barre a sinistra delle notizie, solo mentre il PC suona. Arrivano volume e battito, non le singole note: ogni barra li segue a modo suo.
bool raceMusic(); String canzoneOra(); extern float danceLevel; extern uint32_t danceCount;
static bool suona; static uint32_t suonaVista;   // riquadro presente; ultima volta che c'era musica
static bool musicaOra() { uint32_t n = millis(); if (raceMusic()) { suonaVista = n; return true; } return suona && (int32_t)(n - suonaVista) < 6000; }   // tra una canzone e l'altra resta
static void barre() {
  constexpr int N = 18, K = 8; static float alt[N], meta[N], punta_[N]; static uint32_t prima, cambia, colpi; uint32_t now = millis();
  float dt = min(now - prima, (uint32_t)200) / 1000.f; prima = now; bool vivo = raceMusic(), colpo = colpi != danceCount; colpi = danceCount;
  if (colpo || now - cambia > 130) {
    cambia = now;
    for (int i = 0; i < N; i++) { float bassi = 1 - (float)i / N; meta[i] = !vivo ? 0 : constrain(danceLevel * (.55f + .3f * bassi) * (.45f + random(100) / 90.f) + (colpo ? .35f * bassi : 0), .06f, 1.f); }
  }
  tft.fillRect(12, 205, 136, 30, 0);
  for (int i = 0; i < N; i++) {
    alt[i] += (meta[i] - alt[i]) * min(1.f, dt * (meta[i] > alt[i] ? 22 : 7)); punta_[i] = max(alt[i], punta_[i] - dt * .55f);
    float x = 13 + i * 7.5f; int acc = lrintf(alt[i] * K), p = min(K - 1, (int)lrintf(punta_[i] * K));
    for (int k = 0; k < K; k++) if (k < acc || (k == p && p)) tft.fillRect(x, 231.5f - k * 3.6f, 6, 2.6f, k >= 6 ? ROSA : k >= 4 ? GIALLO : CELESTE);
  }
}
static void titolo() {
  static std::string t; static float w; static uint32_t da; std::string s = canzoneOra().c_str(); if (s.empty()) s = "Musica dal PC";
  uint32_t now = millis(); if (s != t) { t = s; da = now; w = tft.widthF(s.c_str(), 2); }
  constexpr float X = 13, W = 134; float giro = w + 30, x = w > W && now - da > 2000 ? fmodf((now - da - 2000) * .03f, giro) : 0;
  tft.fillRect(X, 187, W, 17, 0); tft.clip0 = X * SC; tft.clip1 = (X + W) * SC;
  testo(s, X - x, 187, 2, TFT_WHITE); if (w > W) testo(s, X - x + giro, 187, 2, TFT_WHITE);
  tft.clip0 = 0; tft.clip1 = 1 << 30;
}
void scrivaniaCarte() {
  suona = musicaOra();
  retroCarta(5, 42, 150, 72, 8, CELESTE, -1, 0); retroCarta(160, 42, 155, 72, 8, GIALLO, 184, 70);
  retroCarta(5, 118, 150, 62, 8, VERDE, -1, 0); retroCarta(160, 118, 155, 62, 8, VIOLA, -1, 0); 
  if (suona) { retroCarta(5, 184, 150, 54, 8, CELESTE, -1, 0); retroCarta(160, 184, 155, 54, 8, ROSA, -1, 0); } else retroCarta(5, 184, 310, 54, 8, ROSA, -1, 0);
}
void scrivania() {
  static const struct { float x, y, w, h; uint16_t c; } Q[] = {{5, 42, 150, 72, CELESTE}, {160, 42, 155, 72, GIALLO}, {5, 118, 150, 62, VERDE}, {160, 118, 155, 62, VIOLA}, {5, 184, 310, 54, ROSA}, {160, 184, 155, 54, ROSA}, {5, 184, 150, 54, CELESTE}};
  for (int i = 0; i < 7; i++) { if (i >= 4 && suona != (i > 4)) continue; auto &q = Q[i]; tft.fillRoundRect(q.x, q.y, q.w, q.h, 8, 0); tft.drawRoundRect(q.x, q.y, q.w, q.h, 8, q.c); }
  std::lock_guard<std::mutex> l(SC_.m); char b[96];
  // ora e data
  static const char *G[] = {"Dom", "Lun", "Mar", "Mer", "Gio", "Ven", "Sab"}, *M[] = {"gennaio", "febbraio", "marzo", "aprile", "maggio", "giugno", "luglio", "agosto", "settembre", "ottobre", "novembre", "dicembre"};
  time_t t = time(nullptr); tm o; localtime_r(&t, &o); strftime(b, sizeof b, "%H:%M", &o);
  tft.setTextSize(2); testo(b, 80, 43, 4, TFT_WHITE, TC_DATUM); tft.setTextSize(1);
  snprintf(b, sizeof b, "%s %d %s", G[o.tm_wday], o.tm_mday, M[o.tm_mon]); testo(b, 80, 95, 2, CELESTE, TC_DATUM);
  // meteo
  if (SC_.meteo) {
    disegnaMeteo(SC_.cod, SC_.giorno, 184, 68);
    snprintf(b, sizeof b, "%.0f", SC_.gradi); testo(b, 211, 45, 4, TFT_WHITE); { float gx = 215 + tft.widthF(b, 4); tft.fillCircle(gx, 51, 3, TFT_WHITE); tft.fillCircle(gx, 51, 1.5f, 0); } testo(citta, 309, 48, 1, GIALLO, TR_DATUM);
    testo(cielo_(SC_.cod), 211, 69, 2, GIALLO);
    snprintf(b, sizeof b, "Oggi %.0f/%.0f  Domani %.0f/%.0f", SC_.min[0], SC_.max[0], SC_.min[1], SC_.max[1]); testo(b, 237, 90, 1, TFT_WHITE, TC_DATUM);
    snprintf(b, sizeof b, "Vento %.0f km/h  Umidita' %d%%", SC_.vento, SC_.umido); testo(b, 237, 101, 1, GRIGIO, TC_DATUM);
  } else testo(SC_.errMeteo ? "Meteo non disponibile" : "Cerco il meteo...", 237, 70, 2, GRIGIO, TC_DATUM);
  // PC
  float v[8]; bool pc = online && sscanf(lastLine, "S;%f;%f;%f;%f;%f;%f;%f;%f", v, v + 1, v + 2, v + 3, v + 4, v + 5, v + 6, v + 7) == 8;
  if (pc) {
    std::string d = campo("Disco C"), lib = campo("C libero"); struct { const char *n; float p; std::string x; } r[4] = {{"CPU", v[0], ""}, {"GPU", v[2], ""}, {"RAM", v[5] > 0 ? v[4] * 100 / v[5] : -1, ""}, {"Disco", d.empty() ? -1 : (float)atof(d.c_str()), lib.empty() ? d : lib}}; if (!lib.empty()) { float g = atof(lib.c_str()); snprintf(b, sizeof b, g >= 1000 ? "%.1fTB liberi" : "%.0fGB liberi", g >= 1000 ? g / 1000 : g); r[3].x = b; }
    for (int i = 0; i < 2; i++) { if (v[i * 2 + 1] > 0) snprintf(b, sizeof b, "%.0f%% %.0fC", v[i * 2], v[i * 2 + 1]); else snprintf(b, sizeof b, "%.0f%%", v[i * 2]); r[i].x = v[i * 2] < 0 ? "-" : b; }
    snprintf(b, sizeof b, "%.0f/%.0f GB", v[4], v[5]); r[2].x = r[2].p < 0 ? "-" : b;
    for (int i = 0; i < 4; i++) { float y = 121 + i * 14; testo(r[i].n, 12, y, 1 + 0, GRIGIO); sbarra(40, y + 3, 44, r[i].p, tinta(r[i].p)); testo(r[i].x, 149, y, 1, TFT_WHITE, TR_DATUM); }
  } else testo("PC non collegato", 80, 141, 2, GRIGIO, TC_DATUM);
  // rete: velocita' del PC con il suo grafico, poi Internet e Wi-Fi del tablet
  if (pc) {
    testo("Scarica", 167, 121, 1, GRIGIO); testo(campo("Download"), 243, 121, 1, VERDE, TR_DATUM); testo("Carica", 167, 133, 1, GRIGIO); testo(campo("Upload"), 243, 133, 1, ROSA, TR_DATUM);
    float m = 100; for (float s : storia) m = max(m, s);
    for (int i = 0; i < 60; i++) { float h = storia[(storiaN + i) % 60] / m * 22; if (h > .3f) tft.fillRect(249 + i, 144 - h, 1.05f, h, VERDE); }
    tft.fillRect(249, 144, 60, .6f, VIOLA);
  } else testo("Velocita' del PC: -", 237, 127, 1, GRIGIO, TC_DATUM);
  int db = wifiDbm, q = db > 0 ? 0 : constrain(2 * (db + 100), 1, 100);
  testo("Internet", 167, 150, 1, GRIGIO); if (SC_.ping >= 0) snprintf(b, sizeof b, "%s, %d ms", SC_.ping < 40 ? "veloce" : SC_.ping < 120 ? "buona" : "lenta", SC_.ping); else snprintf(b, sizeof b, "assente"); testo(b, 309, 150, 1, SC_.ping < 0 ? 0xFA2B : SC_.ping < 120 ? VERDE : 0xFCA8, TR_DATUM);
  testo("Wi-Fi tablet", 167, 164, 1, GRIGIO); if (q) { sbarra(222, 167, 52, q, q > 55 ? VERDE : 0xFCA8); snprintf(b, sizeof b, "%d%%", q); testo(b, 309, 164, 1, TFT_WHITE, TR_DATUM); } else testo("assente", 309, 164, 1, 0xFA2B, TR_DATUM);
  if (suona) { titolo(); barre(); }
  // notizie: con la musica stanno nella meta' destra, piu' piccole e su tre righe
  const float nx = suona ? 168 : 13, nw = suona ? 139 : 294, nc = suona ? 237 : 160; const int nf = suona ? 1 : 2, nr = suona ? 3 : 2;
  int n = SC_.news.size(); testo(suona && fonte() ? "NOTIZIE" : FONTI[fonte()].nome, nx, 187, 1, ROSA);
  if (!n) { testo(!fonte() ? suona ? "Vedi Buddy Configurator" : "Si accendono da Buddy Configurator" : SC_.errNews ? "Notizie non disponibili" : "Cerco le notizie...", nc, 207, nf, GRIGIO, TC_DATUM); return; }
  notizia %= n; snprintf(b, sizeof b, "%d di %d", notizia + 1, n); testo(b, 307, 187, 1, GRIGIO, TR_DATUM);
  std::string s = SC_.news[notizia].t, riga[3]; int k = 0;
  for (size_t i = 0; i < s.size();) {
    size_t e = s.find(' ', i); if (e == std::string::npos) e = s.size(); std::string w = s.substr(i, e - i), p = riga[k].empty() ? w : riga[k] + " " + w; i = e + 1;
    if (tft.textWidth(String(p.c_str()), nf) <= nw) { riga[k] = p; continue; }
    if (k < nr - 1 && !riga[k].empty()) { riga[++k] = w; continue; }
    p = riga[k].empty() ? w : riga[k]; while (p.size() && tft.textWidth(String((p + "...").c_str()), nf) > nw) p.pop_back(); riga[k] = p + "..."; break;
  }
  if (suona) { for (int i = 0; i < 3; i++) testo(riga[i], nx, 200 + i * 11.5f, 1, TFT_WHITE); return; }
  testo(riga[0], 13, riga[1].empty() ? 207 : 199, 2, TFT_WHITE); if (!riga[1].empty()) testo(riga[1], 13, 217, 2, TFT_WHITE);
}
void scrivaniaGiro() {   // a ogni giro mentre la pagina e' sullo schermo
  static uint32_t disegno, cambio, passo_; uint32_t now = millis(); scVista = now ? now : 1; bool rifai = now - disegno > 1000;
  if (now - passo_ >= 1000) { passo_ = now; storia[storiaN] = online ? byteS(campo("Download")) : 0; storiaN = (storiaN + 1) % 60; }
  if (!notiziaDa) notiziaDa = now;
  if (now - notiziaDa > 12000) { notizia++; notiziaDa = now; rifai = true; }
  { std::lock_guard<std::mutex> l(SC_.m); if (cambio != SC_.cambio) { cambio = SC_.cambio; rifai = true; } }
  if (musicaOra() != suona) {   // il riquadro della musica compare o sparisce: si rifa' il fondo della pagina
    retroApri(); retroCarta(3, 2, 106, 36, 8, TFT_CYAN, -1, 0); scrivaniaCarte(); retroPronto();
    tft.fillRect(0, 40, 320, 200, 0); rifai = true;
  }
  static uint32_t barra; if (rifai) { disegno = barra = now; scrivania(); }
  else if (suona && now - barra >= (risparmio() ? 100u : 40u)) { barra = now; titolo(); barre(); }
}
bool scrivaniaTocco(int x, int y) { if (y < 184) return false; if (suona && x < 158) return true; notizia++; notiziaDa = millis(); scrivania(); return true; }   // tocco sulle notizie: la prossima
static void scrivaniaAvvia() {
  static Preferences p; p.begin("scrivania"); citta = semplice(p.getString("citta", "Roma").c_str()); scLat = constrain((float)atof(p.getString("lat", "41.9").c_str()), -90.f, 90.f); scLon = constrain((float)atof(p.getString("lon", "12.5").c_str()), -180.f, 180.f);
  std::thread(scrivaniaThread).detach();
}
