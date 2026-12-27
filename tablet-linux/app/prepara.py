"""Copia i sorgenti della schedina adattandoli allo schermo grande. Gli originali non vengono toccati."""
import sys, re, pathlib
src, out = map(pathlib.Path, sys.argv[1:3]); out.mkdir(parents=True, exist_ok=True)
def cambia(t, *coppie):
    for a, b in coppie:
        assert t.count(a) >= 1, 'non trovato: ' + a
        t = t.replace(a, b)
    return t
leggi = lambda n: (src / n).read_text(encoding='utf-8')
(out / 'ble_bridge.h').write_text(leggi('ble_bridge.h'), encoding='utf-8')
# sul tablet la scena e' piu' alta (178 invece di 160) e sotto restano due righe di testo
(out / 'claude.h').write_text(cambia(leggi('claude.h'), ('FACE_H = 160', 'FACE_H = 178')), encoding='utf-8')
# Menu anni '80: colori al neon per i tasti, e il fondo di retro.inc al posto del nero
m = leggi('main.cpp'); i, j = m.index('const Button HOME_B'), m.index('constexpr int HEADER_H')
tasti = cambia(m[i:j], ('I_ATOM, TFT_RED', 'I_ATOM, 0xB37F'), ('I_BUDDY, TFT_ORANGE', 'I_BUDDY, 0x3F3F'), ('TFT_GREEN', '0x3FF1'), ('TFT_MAGENTA', '0xFA99'), ('TFT_RED', '0xFA2B'), ('TFT_ORANGE', '0xFCA8'), ('TFT_YELLOW', '0xFF29'), ('TFT_CYAN', '0x2F5F'))
m = m[:i] + tasti + m[j:]
(out / 'main.cpp').write_text(cambia(m,
    # solo i tasti scelti con Buddy Configurator; Buddy c'e' sempre
    ('const Button *buttonsFor(int p) {', '''#include "funzioni.h"
int menuQuanti = 0;
const Button *menuTasti() {
  static Button t[8]; static const char *const N[8] = {"m_monitor", "m_claude", "m_audio", "m_app", "m_pc", "m_luce", "m_scrivania", ""};
  if (!menuQuanti) for (int i = 0; i < 8; i++) if (!*N[i] || funz(N[i])) t[menuQuanti++] = HOME_B[i];
  return t;
}
const Button *buttonsFor(int p) {'''),
    ('    case HOME: return HOME_B;', '    case HOME: return menuTasti();'),
    ('int buttonCount(int p) { return p == HOME ? 8 : 6; }', 'int buttonCount(int p) { if (p != HOME) return 6; menuTasti(); return menuQuanti; }'),
    ('  tft.fillScreen(BG);\n  if (p == BUDDY)', '''  if (buttonsFor(p) || p == CONFIRM || p == REACTOR || p == DETAILS) {
    retroApri();
    if (p == HOME) { retroCarta(3, 2, 82, 36, 8, TFT_CYAN, -1, 0); retroCarta(92, 2, 126, 36, 8, 0xB37F, -1, 0); retroCarta(224, 2, 40, 36, 8, 0xB37F, -1, 0); }
    else retroCarta(3, 2, 106, 36, 8, TFT_CYAN, -1, 0);
    if (p == CONFIRM) { retroCarta(15, 50, 290, 50, 8, 0xFF29, -1, 0); retroCarta(15, 125, 140, 80, 8, 0x3FF1, -1, 0); retroCarta(165, 125, 140, 80, 8, 0xFA2B, -1, 0); }
    else if (p == REACTOR) scrivaniaCarte();
    else if (p == DETAILS) registroCarte();
    else for (int i = 0, c = pageCols(p), w = buttonW(p); i < buttonCount(p); i++) {
      int x = (c == 4 ? 4 : 5) + (i % c) * buttonStep(p), y = HEADER_H + (i / c) * 90;
      retroCarta(x, y, w, 86, 8, buttonsFor(p)[i].color, x + w / 2, y + 32);
    }
    retroPronto();
  } else retroChiudi();
  tft.fillScreen(BG);
  if (p == BUDDY)'''),
    # la Scrivania prende il posto del Reattore
    ('"Reattore"', '"Scrivania"'), ('  if (p == REACTOR && !fx.created()) {', '  if (false) {'), ('    if (isLive(p)) waiting();', '    if (p == REACTOR) scrivania(); else if (p == DETAILS) registro(); else if (isLive(p)) waiting();'),
    # il registro di Claude prende il posto dei Dettagli
    ('{"Dettagli", I_LIST', '{"Claude", I_TERM'), ('I_ATOM, I_BUDDY };', 'I_ATOM, I_BUDDY, I_TERM };'),
 ('"Dettagli"', '"Claude"'), ('    details(rows, nd);\n', '    registro();\n'), (' || page == DETAILS || page == REACTOR;\n  tft.setTextDatum', ';\n  tft.setTextDatum'),
    ('    sideBar(4, "CPU", v[1], v[2]);\n    sideBar(264, "GPU", v[3], v[4]);\n', '    scrivania();\n'),
    ('  if (online && !screenOff && page == REACTOR && millis() - lastFrame >= 33) drawReactor();', '  if (!screenOff && page == REACTOR) scrivaniaGiro();\n  if (!screenOff && page == DETAILS) registroGiro();'),
    ('  if (isLive(page) || (y < HEADER_H', '  if (page == REACTOR && scrivaniaTocco(x, y)) return;\n  if (page == DETAILS && registroTocco(x, y)) return;\n  if (isLive(page) || (y < HEADER_H'),
    ('''      tft.fillCircle(x, y, 5, c);
      tft.drawCircle(x, y, 10, c);
      for (int a = 0; a < 360; a += 90) tft.drawArc(x, y, 18, 14, a + 10, a + 70, c, CARD);
''', '''      tft.fillCircle(x, y, 17, c); tft.fillCircle(x, y, 14, CARD);
      for (int a = 0; a < 360; a += 90) tft.fillCircle(x + 11 * sinf(a * DEG_TO_RAD), y + 11 * cosf(a * DEG_TO_RAD), 1, c);
      tft.drawWideLine(x, y, x, y - 9, 2.6f, c); tft.drawWideLine(x, y, x + 6, y + 4, 2.6f, c);
'''),
    ('  tft.fillRoundRect(3, 2, 106, 36, 8, 0x0451);', '  tft.fillRoundRect(3, 2, 106, 36, 8, BG);'), ('  tft.setTextColor(TFT_WHITE, 0x0451);\n  tft.drawString("Menu"', '  tft.setTextColor(TFT_WHITE, BG);\n  tft.drawString("Menu"'),
    ('  tft.fillRoundRect(15, 125, 140, 80, 8, 0x0320);\n  tft.fillRoundRect(165, 125, 140, 80, 8, 0x8000);', '  tft.drawRoundRect(15, 125, 140, 80, 8, 0x3FF1);\n  tft.drawRoundRect(165, 125, 140, 80, 8, 0xFA2B);'),
    ('  tft.setTextColor(TFT_YELLOW, BG);\n  tft.drawString(text, 160, 223, 2);', '  float tw = tft.textWidth(text, 2) + 16; tft.fillRoundRect(160 - tw / 2, 223, tw, 16.5f, 6, 0x1006);\n  tft.setTextColor(TFT_YELLOW);\n  tft.drawString(text, 160, 223, 2);'),
    ('TFT_WHITE, 0x0320', 'TFT_WHITE, BG'), ('TFT_WHITE, 0x8000', 'TFT_WHITE, BG'),
    ('void drawBack() {', '''#include "voce.h"
#include "vista.h"
#include "cura.h"
void tastoGira(); void barraVolume();
void scrivania(); void scrivaniaGiro(); void scrivaniaCarte(); bool scrivaniaTocco(int, int); void registro(); void registroGiro(); void registroCarte(); bool registroTocco(int, int); void registroRiga(const char *); void retroApri(); void retroChiudi(); void retroPronto(); void retroCarta(float, float, float, float, float, uint16_t, float, float);
void drawGira() {  // solo sul tablet: capovolge lo schermo
  tft.fillRoundRect(3, 2, 82, 36, 8, BG);
  tft.drawRoundRect(3, 2, 82, 36, 8, TFT_CYAN);
  // un tablet con due frecce che gli girano attorno
  tft.fillRoundRect(14.5f, 15.5f, 14, 10, 2, TFT_CYAN); tft.fillRect(16.5f, 17.5f, 10, 6, 0x1006);
  for (int k = 0; k < 2; k++) {
    int fine = 232 + k * 180; float g = fine * DEG_TO_RAD, px = 21 - 13 * sinf(g), py = 20 + 13 * cosf(g), tx = -cosf(g), ty = -sinf(g);
    tft.drawArc(21, 20, 13, 12, 115 + k * 180, fine, TFT_WHITE, BG);
    tft.fillTriangle(px + tx * 6, py + ty * 6, px - ty * 4.2f, py + tx * 4.2f, px + ty * 4.2f, py - tx * 4.2f, TFT_WHITE);
  }
  tft.setTextDatum(ML_DATUM);
  tft.setTextColor(TFT_WHITE, BG);
  tft.drawString("Gira", 41, 21, 2);
  // voce di Buddy: 30, 60, 100, muta (i tasti di lato vanno a passi di 10)
  int v = voceVolume(); char V[16]; snprintf(V, sizeof V, v ? "Voce %d%%" : "Voce muta", v * 10);
  tft.fillRoundRect(92, 2, 126, 36, 8, BG);
  tft.drawRoundRect(92, 2, 126, 36, 8, v ? TFT_CYAN : 0xFA2B);
  tft.fillRect(102, 16, 5, 9, TFT_WHITE); tft.fillTriangle(104, 20, 113, 11, 113, 29, TFT_WHITE);
  if (v) tft.drawArc(113, 20, 7, 5, 225, 315, TFT_WHITE, BG); else tft.drawLine(101, 11, 117, 29, TFT_RED);
  if (v > 5) tft.drawArc(113, 20, 11, 9, 225, 315, TFT_WHITE, BG);
  tft.drawString(V, 129, 21, 2);
  // occhi aperti o chiusi: chiusi = fotocamera spenta
  bool o = vistaAperta(); tft.fillRoundRect(224, 2, 40, 36, 8, BG); tft.drawRoundRect(224, 2, 40, 36, 8, o ? TFT_CYAN : 0xFA2B);
  vistaIcona(244, 20, 1.35f, o, TFT_WHITE, BG);
}

void drawBack() {'''),
    ('''    case I_BUDDY:
      tft.fillTriangle(x - 15, y - 4, x - 13, y - 18, x - 2, y - 9, c);
      tft.fillTriangle(x + 15, y - 4, x + 13, y - 18, x + 2, y - 9, c);
      tft.fillCircle(x, y + 2, 15, c);
      tft.fillCircle(x - 6, y, 3, CARD); tft.fillCircle(x + 6, y, 3, CARD);
      tft.fillRect(x - 3, y + 8, 6, 2, CARD);
''', '''    case I_BUDDY:   // solo sul tablet: la faccia vera di Buddy, occhi luminosi con le righe e un sorriso
      for (int s = -1; s <= 1; s += 2) {
        static const uint16_t ALONE[] = {0x1925, 0x1A08, 0x130D}; float ex = x + s * 12.5f, ey = y - 3;
        for (int k = 0; k < 3; k++) { float e = 3 - k; tft.fillRoundRect(ex - 9 - e, ey - 11 - e, 18 + 2 * e, 22 + 2 * e, 6 + e, ALONE[k]); }
        tft.fillRoundRect(ex - 9, ey - 11, 18, 22, 6, 0x05FC); tft.fillRoundRect(ex - 6.5f, ey - 8.5f, 13, 17, 4, 0x3F3F);
        for (float r = -8.5f; r < 9; r += 2.4f) tft.fillRect(ex - 8, ey + r, 16, .5f, 0x04B8);
      }
      tft.drawArc(x, y + 9, 7, 5, 310, 50, 0x3F3F, CARD);
'''),
    ('    case I_BUDDY:   // solo sul tablet', '''    case I_TERM:   // una finestrella con i comandi
      tft.fillRoundRect(x - 18, y - 14, 36, 29, 5, c); tft.fillRoundRect(x - 16, y - 12, 32, 25, 3.5f, CARD); tft.fillRect(x - 16, y - 7, 32, 1.5f, c);
      tft.drawWideLine(x - 11, y - 2, x - 5, y + 3, 2.4f, c); tft.drawWideLine(x - 5, y + 3, x - 11, y + 8, 2.4f, c); tft.fillRoundRect(x - 1, y + 6.5f, 11, 2.4f, 1.2f, c);
      break;
    case I_BUDDY:   // solo sul tablet'''),
    ('  int i = constrain((x - 2) / buttonStep(page), 0, c - 1) + (y >= 130 ? c : 0);\n', '''  // ogni tasto risponde solo dentro il suo riquadro (1 punto di tolleranza): il bordo nero non conta
  int bx = x - (c == 4 ? 4 : 5), by = y - HEADER_H, col = max(bx + 1, 0) / buttonStep(page), row = max(by + 1, 0) / 90;
  if (bx < -1 || col >= c || row > 1 || bx - col * buttonStep(page) > buttonW(page) || by - row * 90 > 86) return;
  int i = col + row * c;
'''),
    ('  if (buttonsFor(page) && page != HOME) drawBack();', '  if (page == HOME) drawGira();\n  if ((buttonsFor(page) && page != HOME) || page == REACTOR || page == DETAILS) drawBack();'),
    ('void header(const char *clock) {', 'void barraNuova(bool);\nvoid barraTempo(bool);\nbool tastiVolume();\nvoid toccoGiro(); void ditoFinto(int);\nbool pieni(int p) { return p == MONITOR || p == BUDDY; }\nvoid header(const char *) {'),
    ('  tft.drawString(TITLES[page], compact', '  if (page != HOME) tft.drawString(TITLES[page], compact'),
    ('  tft.setTextDatum(TR_DATUM);\n  tft.drawString(clock, 314, compact ? 4 : 12, 2);\n', '  barraNuova(compact);\n'),
    ('  checkTouch();\n  delay(5);', '  if (!screenOff) barraTempo(pieni(page));\n  if (tastiVolume() && page == HOME && !screenOff) drawGira();\n  checkTouch();\n  toccoGiro();\n  vistaGiro(page == BUDDY && !screenOff);\n  curaGiro(page == BUDDY && !screenOff);\n  delay(5);'),
    ('void handleLine() {\n', 'void chiudi();\nvoid attLine(const char *);\nvoid tap(int, int);\nvoid handleLine() {\n  if (!strncmp(line, "C;", 2)) { registroRiga(line); return; }\n  if (!strncmp(line, "W;", 2)) { attLine(line); return; }\n  if (!strncmp(line, "TIENI;", 6)) { ditoFinto(line[6] == 49); if (line[6] == 49) tap(160, 120); return; }\n  if (!strncmp(line, "VOCE;", 5)) { voce(constrain(atoi(line + 5), 0, V_QUANTE - 1), true); return; }\n  int ca, cb; if (sscanf(line, "CURA;%d", &ca) == 1) { curaInizia(ca); return; }\n  if (sscanf(line, "BISOGNO;%d;%d", &ca, &cb) == 2) { curaBisogno(ca, cb); return; }\n  if (sscanf(line, "DITO;%d;%d", &ca, &cb) == 2) { ditoFintoA(ca, cb); return; }\n  if (sscanf(line, "MARG;%d", &ca) == 1) { ditoFintoA(-1000, ca); tap(0, ca); return; }\n  if (!strcmp(line, "ESCI")) { chiudi(); return; }  // libera la porta USB per la manutenzione\n'),
    ('  const Button *set = buttonsFor(page);', '  if (page == HOME && y < HEADER_H && x < 1) return;\n  if (page == HOME && y < HEADER_H && x < 88) { tastoGira(); return; }\n  if (page == HOME && y < HEADER_H && x > 90 && x < 220) { if (voceGiro()) voce(V_TOCCO, true); barraVolume(); drawGira(); return; }\n  if (page == HOME && y < HEADER_H && x > 222 && x < 266) { vistaCambia(); voce(vistaAperta() ? V_STUPORE : V_UFFA, true); drawGira(); return; }\n  const Button *set = buttonsFor(page);')), encoding='utf-8')
(out / 'claude.cpp').write_text(cambia(leggi('claude.cpp'),
    ('  pcUpdate();\n', '  pcUpdate();\n  attVoce(dancing());\n  vistaReagisci();\n  if (attCambiata()) dirty = true;\n  if (curaCambiata()) dirty = true;\n'),
    ('  tft.drawString(t, 6, 185, 2);\n', '''  bool att = attivita() && !allWait() && pcMood != M_HOT && pcMood != M_SPIRAL;
  String frase = att ? attFrase() : String(t);
  if (att) tft.setTextColor(TFT_YELLOW, BG);
  while (att && tft.textWidth(frase, 2) > (live ? 218 : 308)) frase = frase.substring(0, frase.length() - 1);
  if (att && attGioco()) {  // il nome del gioco in grande
    String n = attNome(); int font = tft.textWidth(n, 4) <= 308 ? 4 : 2;
    songShown = false;
    tft.setTextDatum(TC_DATUM); tft.setTextColor(TFT_WHITE, BG);
    tft.drawString(n, 160, font == 4 ? 207 : 212, font);
    return;
  }
  tft.drawString(frase, 6, riga, 2);
'''),
    ('  tft.drawString(String(total + vTotal) + (total + vTotal == 1 ? " sessione  " : " sessioni  ") +', '  if (conClaude()) tft.drawString((att ? String() : String(total + vTotal) + (total + vTotal == 1 ? " sessione  " : " sessioni  ")) +'),
    ('  int busy = allRun();\n', '''  int busy = allRun();
  if (ascoltoStato() && !promptId.length()) { ascoltoDraw(22); return; }
  if (!promptId.length() && !allWait() && now >= forceUntil && curaDraw(22)) return;
  // Imita il programma aperto sul PC; con musica o Claude al lavoro si alterna, il gioco resta sempre.
  if (attivita() && now >= forceUntil && now >= moodUntil && !promptId.length() && !allWait() && pcMood != M_HOT && pcMood != M_SPIRAL &&
      (attGioco() || attDa() < 12000 || (!dancing() && !busy) || now % 24000 < 15000)) {
    attivitaDraw(22);
    return;
  }
'''),
    (': busy            ? M_BUSY : idleMood(now);', ': busy            ? M_BUSY : vistaAssente() > 184000 ? M_SLEEP : vistaAssente() > 180000 ? M_YAWN : idleMood(now);'),
    ('"Claude Buddy"', '"Buddy"'),
    # senza Claude Buddy resta sveglio e non mostra sessioni ne' richieste
    ('static bool anyLive() { return ', 'static bool anyLive() { return !conClaude() || '),
    ('void vscodeLine(const char *s) {', 'void vscodeLine(const char *s) {\n  if (!conClaude()) return;'),
    ('void musicLine(const char *s) {', 'void musicLine(const char *s) {\n  static const bool on = funz("musica"); if (!on) return;'),
    ('void songLine(const char *s) {', 'void songLine(const char *s) {\n  static const bool on = funz("musica"); if (!on) return;'),
    ('// Titolo del brano: fermo se ci sta', 'String canzoneOra() { return song; }   // per la Scrivania\n// Titolo del brano: fermo se ci sta'),
    ('now - frame < 33)', 'now - frame < (risparmio() ? 80 : 33))'),
    ('static void header() {', 'void barraNuova(bool);\nstatic void header() {'),
    ('  if (clockBase >= 0) {', '  barraNuova(true);\n  if (false) {'),
    ('  scene = prefs.getUChar("scene");', '  scene = false;  // niente gara: il tocco fa reagire Buddy'),
    ("""  scene = !scene;
  prefs.putUChar("scene", scene);
  if (!scene) setMood(M_HEART, 1500);  // contento di essere tornato
  Serial.printf("SCENE;%d\\n", scene);
""", """  // Tocco breve = reazione (quando si alza il dito); tenuto premuto = ascolta e poi ripete.
  if (ditoGiu()) { premuto = millis() | 1; return; }
  reagisci();
}

void toccoGiro() {
  static bool ascolta = false; uint32_t now = millis();
  if (ascolta) { if (!ditoGiu()) { ascolta = false; premuto = 0; ascoltoFine(); } return; }
  if (!premuto) return;
  if (!ditoGiu()) { premuto = 0; reagisci(); }
  else if ((int32_t)(now - premuto) > 350 && !promptId.length()) { if (!voceVolume()) { premuto = 0; barraVolume(); } else ascolta = ascoltoInizia(); }
}

static void vistaReagisci() {
  int e = vistaFatto(); static uint32_t saluto; uint32_t now = millis();
  if (!e || promptId.length() || allWait() || now < moodUntil || ascoltoStato()) return;
  bool parla = !attZitto();   // in chiamata solo la faccia
  if (e == 1) { setMood(M_CELEBRATE, 2600); if (parla && (!saluto || now - saluto > 120000)) voce(V_EVVIVA); saluto = now; }
  else if (e == 2) setMood(M_HEART, 1600);
  else if (e == 3) { setMood(M_GIGGLE, 1900); if (parla) voce(V_RISATA, true); }
  else { setMood(M_SURPRISE, 1500); if (parla) voce(V_STUPORE, true); }
}

static void reagisci() {
  // Un tocco lo diverte; quattro di fila lo fanno arrabbiare.
  static uint32_t lastTap, angryUntil; static int taps; uint32_t now = millis();
  taps = now - lastTap < 2500 ? taps + 1 : 1; lastTap = now;
  if (taps >= 4 || now < angryUntil) {
    if (taps >= 4) taps = 0;
    angryUntil = now + 4000; setMood(M_ANGRY, 4500); voce(V_RABBIA, true); return;
  }
  static const uint8_t M[] = {M_GIGGLE, M_HEART, M_SURPRISE, M_WINK, M_GIGGLE};
  static const int8_t T[] = {V_TOCCO, V_TOCCO, V_TOCCO, V_RISATA, V_PERNACCHIA, V_EVVIVA, V_STARNUTO};
  setMood(M[random(5)], 1800); voce(T[random(7)], true);
"""),
    ('    setMood(yes ? M_HEART : M_DIZZY, 2500);\n', '    setMood(yes ? M_HEART : M_DIZZY, 2500);\n    voce(yes ? V_EVVIVA : V_UFFA);\n'),
    ('extern TFT_eSPI tft;', 'extern TFT_eSPI tft;\n#include "funzioni.h"\nstatic bool conClaude() { static const bool on = funz("claude"); return on; }\n#include "voce.h"\n#include "vista.h"\n#include "cura.h"\nstatic void vistaReagisci(); bool attZitto(); bool risparmio();\nvoid attVoce(bool);\nbool ditoGiu(); void barraVolume(); void ascoltoDraw(int y); static void reagisci(); static uint32_t premuto;\nString indirizzo();\nvoid attLine(const char *); bool attCambiata(); bool attivita(); bool attGioco(); uint32_t attDa(); const String &attNome(); String attFrase(); void attivitaDraw(int y);'),
    ('void claudeTap(int x, int y) {\n  if (blePasskey()) return;\n', 'void claudeTap(int x, int y) {\n  if (blePasskey()) return;\n  if (promptId.length()) { if (toccoMargine() >= 0) return; }   // la fascia a sinistra non risponde al posto tuo\n  else if (curaTocco(x, y)) return;\n'),
    ('void claudeClose() { faceClose();', 'void claudeClose() { curaTogliMargine(); faceClose();'),
    ('static void drawStatus() {\n', '''static void drawStatus() {
  if (!allWait() && curaNanna()) {   // la copertina continua fino in fondo
    songShown = false; tft.fillRect(16, 199.7f, 288, 40.3f, 0x3C9F);
    for (int r = 0; r < 3; r++) for (int c = r & 1; c < 15; c += 2) tft.fillCircle(34 + c * 18, 208 + r * 11, 2.6f, 0xFEA0);
    if (*curaTesto()) { tft.fillRoundRect(60, 204, 200, 32, 12, 0x3C9F); tft.setTextDatum(TC_DATUM); tft.setTextColor(TFT_WHITE, 0x3C9F); tft.drawString(curaTesto(), 160, 207, 4); }
    return;
  }
  bool due = !anyLive() || entries[0].length() || msg.length() || vRun || vWait || (dancing() && song.length()); const int riga = due ? 203 : 212;   // una riga sola: al centro
  if (const char *c = allWait() ? "" : curaTesto(); *c) {   // Buddy chiede qualcosa o ci sta giocando
    songShown = false; tft.setTextDatum(TC_DATUM); tft.setTextColor(TFT_WHITE, BG); tft.drawString(c, 160, 207, 4); return;
  }
'''),
    ('    if (!songShown) tft.drawString("Developer > Open Hardware Buddy", 6, 204, 2);\n    tft.drawString("Nome Bluetooth: " + devName, 6, 222, 2);', '    if (!songShown) tft.drawString("Aspetto il monitor del PC  " + indirizzo(), 6, 221, 2);'),
    ('" token", 314, 185, 2);', '" token", 314, riga, 2);'), ('wrapped(first, 6, 204, 308, 1);', 'wrapped(first, 6, 221, 308, 1);'),
    ('  wrapped(second, 6, 222, 308, 1);\n', ''), ('  bar.pushSprite(6, 204);', '  bar.pushSprite(6, 221);')), encoding='utf-8')
f = leggi('face.cpp')
f = cambia(f, ('    g.dx = lookX; g.dy = lookY;\n', '    g.dx = lookX; g.dy = lookY; vistaVede(g.dx, g.dy);\n'),
    ('  static uint32_t lastCount = 0, stepAt', '  if (mood == M_HEART || mood == M_GIGGLE || mood == M_SURPRISE || mood == M_WINK || mood == M_CELEBRATE) { float ox, oy; if (vistaVede(ox, oy)) { g.dx += ox; g.dy += oy * .6f; } }\n  static uint32_t lastCount = 0, stepAt'))
f = cambia(f, ('  f.fillSprite(0);\n  int H = small ? FACE_SMALL_H : FACE_H;', '  f.fillSprite(0); f.shift = small ? 0 : 9;\n  int H = small ? FACE_SMALL_H : FACE_H;'), ('cy = H / 2 + s.dy * z,', 'cy = (small ? H / 2 : 80) + s.dy * z,'), ('  f.pushSprite(0, y, 0, 0, FACE_W, H);', '  f.shift = 0; f.pushSprite(0, y, 0, 0, FACE_W, H);'))
f, k = re.subn(r'  for \(int yy = 1; yy < H; yy \+= 4\)\n.*?\n    }\n', '  f.scanlines(H);\n', f, count=1, flags=re.S); assert k == 1
(out / 'face.cpp').write_text('#include "funzioni.h"\n#include "voce.h"\n#include "vista.h"\n#include "cura.h"\n' + f + '\n' + pathlib.Path(__file__).with_name('attivita.inc').read_text(encoding='utf-8') + '\n' + pathlib.Path(__file__).with_name('cura.inc').read_text(encoding='utf-8'), encoding='utf-8')
r = leggi('race.cpp')
a, b = r.index('static inline void dot('), r.index('static void fillPoly(')
r = r[:a] + '''static inline void dot(int x, int y, uint8_t c) {
  for (int j = y; j < y + 3; j++) for (int i = x; i < x + 3; i++)
    if ((unsigned)i < (unsigned)W && (unsigned)j < (unsigned)H) px[j * W + i] = c;
}
static void span(int x0, int x1, int y, uint8_t c, bool dither) {
  if ((unsigned)y >= (unsigned)H) return;
  x0 = max(x0, 0); x1 = min(x1, W - 1);
  if (x0 > x1) return;
  if (dither) { for (int x = x0 + ((x0 + y) & 1); x <= x1; x += 2) px[y * W + x] = c; }
  else memset(px + y * W + x0, c, x1 - x0 + 1);
}
''' + r[b:]
r = cambia(r,
    ('W = FACE_W, H = FACE_H, HUD_Y = 158', 'W = 1067, H = 533, HUD_Y = 526'),
    ('-1.0f, 400.0f)', '-1.0f, 1300.0f)'), ('-2.0f, 400.0f)', '-2.0f, 1300.0f)'),
    ('focal = 190', 'focal = 633'),
    ('focal = min(wantFocal, 380.0f) *', 'focal = SC * min(wantFocal, 380.0f) *'),
    ('memset(px, SKY * 17, W / 2 * horizon)', 'memset(px, SKY, W * horizon)'),
    ('memset(px + W / 2 * horizon, GROUND * 17, W / 2 * (H - horizon))', 'memset(px + W * horizon, GROUND, W * (H - horizon))'),
    ('horizon - 30 - i * 53 % 90', 'horizon - 100 - i * 177 % 300'),
    ('canvas.fillCircle(W / 2 + focal * tanf(m), horizon - 46, 9, WHITE_)', 'canvas.fillCircle((W / 2 + focal * tanf(m)) / SC, horizon / SC - 46, 9, WHITE_)'),
    ('tall = 7 + i * i * 7 % 23', 'tall = (7 + i * i * 7 % 23) * SC'),
    ('for (int k = 0; k < 4; k++)\n        if (i * 5 + k * 3 & 2) dot(x + 2 + k * 5 % max(w - 2, 1), horizon - 3 - (k * 7 + i) % tall',
     'for (int k = 0; k < 4; k++)\n        if (i * 5 + k * 3 & 2) dot(x + 6 + k * 17 % max(w - 9, 1), horizon - 8 - (k * 23 + i * 3) % max(tall - 6, 1)'),
    ('fabsf(x0) > 900 || fabsf(x1) > 900 || fabsf(x2) > 900', 'fabsf(x0) > 3000 || fabsf(x1) > 3000 || fabsf(x2) > 3000'),
    ('for (int k = 0; k < w; k++) canvas.drawLine(x0 + k, y0, x1 + k, y1, SMOKE1);\n      canvas.drawLine(x1, y1, x2, y2, SMOKE1);\n      canvas.fillCircle(x2, y2, constrain((int)(focal * 0.22f / z), 1, 9), LAMP);',
     'canvas.drawWideLine(x0 / SC, y0 / SC, x1 / SC, y1 / SC, max(0.6f, w / SC), SMOKE1);\n      canvas.drawWideLine(x1 / SC, y1 / SC, x2 / SC, y2 / SC, max(0.6f, w / SC * 0.7f), SMOKE1);\n      canvas.fillCircle(x2 / SC, y2 / SC, constrain(focal / SC * 0.22f / z, 0.6f, 9.0f), LAMP);'),
    ('fabsf(x) > 600', 'fabsf(x) > 2000'), ('min(46, (int)(focal', 'min(153, (int)(focal'),
    ('for (int q = 0; q < 2; q++) span(238 + i * 6, 242 + i * 6, HUD_Y - k * 3 - q', 'for (int q = 0; q < 7; q++) span(793 + i * 20, 807 + i * 20, HUD_Y - k * 10 - q'))
(out / 'race.cpp').write_text(r, encoding='utf-8')
