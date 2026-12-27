// ---------- Buddy Configurator: "buddy leggi" e "buddy imposta" ----------
// Il PC non scrive mai i file da solo: manda righe gruppo.chiave=valore e qui passano solo quelle dell'elenco, coi valori ammessi.
#include "funzioni.h"
int funz(const char *nome, int predefinito) { static Preferences *p = nullptr; if (!p) { p = new Preferences; p->begin("funzioni"); } return p->getInt(nome, predefinito); }
struct Voce_ { const char *gruppo, *chiave; char tipo; float min, max; const char *def; };   // tipo: i intero, f decimale, t testo
static const Voce_ VOCI_[] = {
  {"funzioni", "m_monitor", 'i', 0, 1, "1"}, {"funzioni", "m_claude", 'i', 0, 1, "1"}, {"funzioni", "m_audio", 'i', 0, 1, "1"}, {"funzioni", "m_app", 'i', 0, 1, "1"}, {"funzioni", "m_pc", 'i', 0, 1, "1"}, {"funzioni", "m_luce", 'i', 0, 1, "1"}, {"funzioni", "m_scrivania", 'i', 0, 1, "1"},
  {"funzioni", "cura", 'i', 0, 1, "1"}, {"funzioni", "pappagallo", 'i', 0, 1, "1"}, {"funzioni", "programmi", 'i', 0, 1, "1"}, {"funzioni", "musica", 'i', 0, 1, "1"}, {"funzioni", "claude", 'i', 0, 1, "1"}, {"funzioni", "comandi", 'i', 0, 1, "0"}, {"funzioni", "chiacchiere", 'i', 0, 1, "1"}, {"funzioni", "griglia", 'i', 0, 1, "1"}, {"funzioni", "notizie", 'i', 0, 5, "1"},
  {"cura", "notte", 'i', 0, 1, "1"}, {"cura", "da", 'i', 0, 23, "23"}, {"cura", "a", 'i', 0, 23, "8"}, {"voce", "vol10", 'i', 0, 10, "8"}, {"vista", "aperti", 'i', 0, 1, "1"}, {"monitor", "light", 'i', 10, 100, "100"}, {"schermo", "girato", 'i', 0, 1, "1"},
  {"scrivania", "citta", 't', 0, 18, "Roma"}, {"scrivania", "lat", 'f', -90, 90, "41.9"}, {"scrivania", "lon", 'f', -180, 180, "12.5"}};
static int configLeggi() {
  puts("buddy-config 1");
  for (auto &v : VOCI_) { Preferences p; p.begin(v.gruppo); printf("%s.%s=%s\n", v.gruppo, v.chiave, p.getString(v.chiave, v.def).c_str()); }
  printf("batteria=%d\ncorrente=%d\n", readInt(env("BUDDY_BAT", "/sys/class/power_supply/battery/capacity"), -1), readInt(env("BUDDY_CORRENTE", "/sys/class/power_supply/charger/online"), 0));
  puts("fine"); return 0;
}
static int configImposta() {   // o tutto o niente
  char b[256]; std::vector<std::pair<const Voce_ *, std::string>> ok; bool fine = false;
  while (fgets(b, sizeof b, stdin)) {
    b[strcspn(b, "\r\n")] = 0; if (!strcmp(b, "fine")) { fine = true; break; } if (!*b) continue;
    char *q = strchr(b, '='); const Voce_ *t = nullptr; if (q) { *q = 0; for (auto &v : VOCI_) if (std::string(v.gruppo) + "." + v.chiave == b) t = &v; }
    if (!t) { printf("ERRORE voce sconosciuta: %.60s\n", b); return 1; }
    std::string x = q + 1; char *e; bool buono;
    if (t->tipo == 't') { buono = x.size() >= 1 && x.size() <= t->max; for (unsigned char c : x) buono = buono && c >= 32 && c < 127 && c != '='; }
    else { double d = t->tipo == 'i' ? (double)strtol(x.c_str(), &e, 10) : strtod(x.c_str(), &e); buono = !x.empty() && !*e && d >= t->min && d <= t->max; }
    if (!buono) { printf("ERRORE valore non valido: %s\n", b); return 1; }
    ok.push_back({t, x});
  }
  if (!fine) { puts("ERRORE elenco incompleto"); return 1; }   // collegamento caduto a meta'
  std::map<std::string, Preferences> g; for (auto &v : ok) { if (!g.count(v.first->gruppo)) g[v.first->gruppo].begin(v.first->gruppo); g[v.first->gruppo].putString(v.first->chiave, String(v.second.c_str())); }
  for (auto &v : ok) { Preferences p; p.begin(v.first->gruppo); if (strcmp(p.getString(v.first->chiave, "").c_str(), v.second.c_str())) { puts("ERRORE scrittura"); return 1; } }
  printf("OK %d\n", (int)ok.size()); return 0;
}
