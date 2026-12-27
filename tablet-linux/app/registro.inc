// ---------- Claude: le azioni che Claude Code sta facendo sul PC (al posto dei Dettagli) ----------
// Il PC manda le righe solo mentre questa pagina le chiede, gia' ripulite; qui restano in memoria e non si scrivono da nessuna parte.
// Dal PC: "C;Z" ricomincia, "C;S;stato;progetto", "C;R;numero|esito|ora|verbo|testo|comando completo" (separati dal carattere 31).
struct Azione { long n; int esito; std::string ora, verbo, testo, tutto; };   // esito: 0 in corso, 1 riuscita, 2 fallita, 3 interrotta
static std::vector<Azione> az; static int azStato = -1; static std::string azProgetto; static bool azNuovo; static long azAperta;
static uint32_t azChiesto, azRisposta, azNota;   // azNota: fino a quando mostrare l'avviso in alto
constexpr float AY = 73; constexpr int AN = 14; constexpr float AR = 11.6f;   // righe di testo nel riquadro, altezza di una
static float azY[AN]; static int azAlta[AN];   // dove sta ogni azione e quante righe occupa (0 = non ci sta)
void registroCarte() { retroCarta(5, 42, 310, 24, 8, VERDE, -1, 0); retroCarta(5, 70, 310, 168, 8, CELESTE, -1, 0); azChiesto = 0; azAperta = 0; }
void registroRiga(const char *s) {
  azNuovo = true; azRisposta = millis();
  if (s[2] == 'Z') { az.clear(); azAperta = 0; }
  else if (s[2] == 'S' && s[3] == ';') { azStato = constrain(atoi(s + 4), 0, 2); const char *p = strchr(s + 4, ';'); azProgetto = semplice(p ? p + 1 : ""); }
  else if (s[2] == 'R' && s[3] == ';') {
    std::string c[6]; int k = 0; for (const char *p = s + 4; *p; p++) if (*p == 31) { if (++k > 5) return; } else c[k] += *p;
    if (k != 5) return;
    Azione a{atol(c[0].c_str()), constrain(atoi(c[1].c_str()), 0, 3), semplice(c[2]).substr(0, 5), semplice(c[3]).substr(0, 10), semplice(c[4]), ""};
    for (char x : c[5]) if (x >= 32 && x < 127 && a.tutto.size() < 600) a.tutto += x;
    for (auto &r : az) if (r.n == a.n) { r = a; return; }
    az.push_back(a); if (az.size() > AN) az.erase(az.begin());
  }
}
static uint16_t azTinta(const std::string &v) {
  return v == "Legge" ? CELESTE : v == "Modifica" || v == "Scrive" ? GIALLO : v == "Esegue" ? ROSA : v == "Cerca" || v == "Web" || v == "Apre" ? VIOLA : v == "Chiede" ? 0xFCA8 : VERDE;
}
static void azEsito(int i, int e) {
  if (!azAlta[i]) return;
  float x = 303, y = azY[i] + 4.6f; tft.fillRect(x - 6, y - 5.5f, 12, 11, 0);
  if (e == 1) { tft.drawWideLine(x - 4, y, x - 1, y + 3, 2, VERDE); tft.drawWideLine(x - 1, y + 3, x + 4, y - 4, 2, VERDE); }
  else if (e == 2) { tft.drawWideLine(x - 3.5f, y - 3.5f, x + 3.5f, y + 3.5f, 2, 0xFA2B); tft.drawWideLine(x - 3.5f, y + 3.5f, x + 3.5f, y - 3.5f, 2, 0xFA2B); }
  else if (e == 3) tft.fillRoundRect(x - 4, y - 1, 8, 2, 1, GRIGIO);
  else { int q = millis() / 250 % 3; for (int k = 0; k < 3; k++) tft.fillCircle(x - 4 + k * 4, y, k == q ? 1.7f : 1, k == q ? TFT_WHITE : GRIGIO); }
}
static std::string azCorta(std::string s, float w, int f) {
  if (tft.widthF(s.c_str(), f) <= w) return s;
  while (s.size() && tft.widthF((s + "...").c_str(), f) > w) s.pop_back();
  return s + "...";
}
void registro() {
  tft.fillRoundRect(5, 42, 310, 24, 8, 0); tft.drawRoundRect(5, 42, 310, 24, 8, VERDE); tft.fillRoundRect(5, 70, 310, 168, 8, 0); tft.drawRoundRect(5, 70, 310, 168, 8, CELESTE);
  bool vivo = online && azRisposta; const char *t = !online ? "PC non collegato" : azStato == 1 ? "AL LAVORO" : azStato == 2 ? "ASPETTA TE" : azStato == 0 ? "HA FINITO" : "In attesa del PC...";
  uint16_t c = !vivo ? GRIGIO : azStato == 1 ? VERDE : azStato == 2 ? 0xFCA8 : CELESTE;
  tft.fillCircle(17, 54, 4, c); testo(t, 27, 46, 2, c); if (vivo && !azProgetto.empty()) testo(azCorta(azProgetto, 170, 2), 307, 46, 2, TFT_WHITE, TR_DATUM);
  if (azNota) { tft.fillRoundRect(6, 43, 308, 22, 7, 0); testo(funz("comandi", 0) ? "Nessun altro dettaglio" : "Si accende da Buddy Configurator", 160, 46, 2, GIALLO, TC_DATUM); }
  if (azAperta) for (auto &a : az) if (a.n == azAperta) {   // il comando completo di una riga
    testo(a.ora + "  " + a.verbo, 13, AY, 2, azTinta(a.verbo)); testo("Tocca per chiudere", 307, AY + 2, 1, GRIGIO, TR_DATUM);
    size_t i = 0; for (int r = 0; r < 12 && i < a.tutto.size(); r++) { size_t n = 1; while (i + n < a.tutto.size() && tft.widthF(a.tutto.substr(i, n + 1).c_str(), 1) <= 292) n++; testo(a.tutto.substr(i, n), 13, AY + 19 + r * 11.8f, 1, TFT_WHITE); i += n; }
    return;
  }
  azAperta = 0;
  if (az.empty()) { testo(online ? "Ancora nessuna azione da mostrare" : "Accendi il PC per vedere cosa fa Claude", 160, 145, 2, GRIGIO, TC_DATUM); return; }
  constexpr float TX = 91, TW = 203; std::string r[AN][2]; int libere = AN, prima = az.size();   // dalla piu' nuova all'indietro, finche' ci stanno
  for (int &h : azAlta) h = 0;
  for (int i = az.size() - 1; i >= 0; i--) {
    const std::string &t = az[i].testo; size_t n = t.size();
    if (tft.widthF(t.c_str(), 1) > TW) { while (n > 1 && tft.widthF(t.substr(0, n).c_str(), 1) > TW) n--; size_t s = t.rfind(' ', n); if (s != std::string::npos && s > n / 2) n = s; }
    r[i][0] = t.substr(0, n); if (n < t.size()) r[i][1] = azCorta(t.substr(n + (t[n] == ' ')), TW, 1);
    int h = r[i][1].empty() ? 1 : 2; if (h > libere) break;
    libere -= h; azAlta[i] = h; prima = i;
  }
  float y = AY; for (int i = prima; i < (int)az.size(); i++) {
    auto &a = az[i]; azY[i] = y; testo(a.ora, 12, y, 1, GRIGIO); testo(a.verbo, 43, y, 1, azTinta(a.verbo));
    for (int k = 0; k < azAlta[i]; k++) testo(r[i][k], TX, y + k * AR, 1, TFT_WHITE);
    azEsito(i, a.esito); y += azAlta[i] * AR;
  }
}
void registroGiro() {
  static uint32_t disegno, punti; static bool col; uint32_t now = millis();
  if (online && (!azChiesto || now - azChiesto > 3000)) { azChiesto = now ? now : 1; Serial.printf("CLA;%d;%d\n", funz("comandi", 0) ? 1 : 0, az.empty() ? 0 : 1); }
  if (azNota && (int32_t)(now - azNota) > 0) { azNota = 0; azNuovo = true; }
  if (azNuovo || col != online || now - disegno > 5000) { azNuovo = false; col = online; disegno = punti = now; registro(); }
  else if (!azAperta && now - punti > 250) { punti = now; for (int i = 0; i < (int)az.size(); i++) if (!az[i].esito) azEsito(i, 0); }
}
bool registroTocco(int, int y) {
  if (azAperta) { azAperta = 0; registro(); return true; }
  int i = 0; while (i < (int)az.size() && !(azAlta[i] && y >= azY[i] && y < azY[i] + azAlta[i] * AR)) i++;
  if (i >= (int)az.size()) return false;
  if (!az[i].tutto.empty()) { azAperta = az[i].n; azNota = 0; } else { azNota = millis() + 3500; if (!azNota) azNota = 1; }
  registro();
  return true;
}
