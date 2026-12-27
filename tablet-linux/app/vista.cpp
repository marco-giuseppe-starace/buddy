#include <Arduino.h>
#include <Preferences.h>
#include <TFT_eSPI.h>
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <sys/wait.h>
#include <unistd.h>
#include "vista.h"
#include "cura.h"
extern TFT_eSPI tft; bool schermoGirato(); bool risparmio();
static Preferences pr; static int aperta = -1;
static pid_t pid; static int tubo = -1; static uint32_t nato, riprova, riga, fermato, servito; static int guasti; static bool pulisci, pulendo;
static uint32_t visto, accesaDa, daQuando; static bool presente, mai = true; static int conta, evento;
static float vx, vy, vs, sx, sy;

static const char *exe() { const char *e = getenv("BUDDY_OCCHI"); return e && *e ? e : "/usr/local/bin/occhi"; }
bool vistaAperta() { if (aperta < 0) { pr.begin("vista"); aperta = pr.getInt("aperti", 1); } return aperta; }
static void ferma() { if (pid > 0 && !fermato && !pulendo) { kill(pid, SIGTERM); fermato = millis() | 1; } }
void vistaCambia() { aperta = !vistaAperta(); pr.putInt("aperti", aperta); guasti = 0; riprova = 0; if (!aperta) ferma(); }
void vistaRiparti() { ferma(); riprova = 0; }
bool vistaAccesa() { return pid > 0 && accesaDa; }

static void avvia(const char *arg) {
  int p[2]; if (pipe2(p, O_CLOEXEC)) return;
  pid = fork();
  if (!pid) { dup2(p[1], 1); for (int i = 3; i < 256; i++) close(i); execl(exe(), "occhi", arg, (char *)0); _exit(127); }
  close(p[1]); if (pid < 0) { close(p[0]); pid = 0; riprova = millis() + 5000; return; }
  tubo = p[0]; fcntl(tubo, F_SETFL, O_NONBLOCK); nato = riga = millis(); fermato = 0; accesaDa = 0; conta = 0;
}
static void visoLinea(const char *l) {
  static uint32_t gioco, vicino, cucu; static bool grande; uint32_t now = millis(); float x, y, s; riga = now; if (!accesaDa) { accesaDa = now | 1; guasti = 0; }
  if (sscanf(l, "F %f %f %f", &x, &y, &s) == 3) {
    vx = x; vy = y; vs = s; if (conta < 3) { conta++; if (conta < 3) return; }
    if (!presente) {
      uint32_t via = now - max(visto, accesaDa); presente = true;
      if (mai || via > 60000) evento = 1; else if (via > 15000) evento = 2;
      else if (grande && visto && now - visto > 600 && now - visto < 4000) {   // cucu': si nasconde e torna, almeno due volte di fila
        if (gioco && now - gioco < 8000 && now - cucu > 2500) { evento = 3; cucu = now; } gioco = now;
      }
      mai = false; daQuando = now;
    }
    visto = now; grande = s > 20;
    if (s > 72) { if (!vicino || now - vicino > 20000) evento = 4; vicino = now; }
  } else { conta = 0; if (presente && now - visto > 500) presente = false; }
}
void vistaGiro(bool serve) {
  static char b[256]; static int n = 0; uint32_t now = millis(); if (serve) servito = now; bool vuole = vistaAperta() && !risparmio() && !notte() && servito && now - servito < 1500;
  if (tubo >= 0) {
    ssize_t k; while ((k = read(tubo, b + n, sizeof b - 1 - n)) > 0) { n += k; b[n] = 0; char *p = b; while (char *q = strchr(p, '\n')) { *q = 0; visoLinea(p); p = q + 1; } n = strlen(p); memmove(b, p, n + 1); if (n > 200) n = 0; }
  }
  now = millis();   // le righe lette qui sopra possono essere piu' fresche
  if (pid > 0) {
    if (!vuole) ferma();
    if ((int32_t)(now - riga) > 8000 || (fermato && (int32_t)(now - fermato) > 4000)) { kill(pid, SIGKILL); pulisci = true; riga = now; }   // bloccato: poi toglie corrente
    if (waitpid(pid, nullptr, WNOHANG)) {
      if (!fermato && !pulendo) { guasti++; riprova = now + (guasti < 6 ? 4000 : 300000); }
      pid = 0; pulendo = false; close(tubo); tubo = -1; n = 0; accesaDa = 0; presente = false;
    }
    return;
  }
  if (pulisci) { pulisci = false; avvia("spegni"); pulendo = pid > 0; return; }
  if (!vuole || (riprova && (int32_t)(now - riprova) < 0)) return;
  if (access(exe(), X_OK)) { riprova = now + 60000; return; }
  avvia(schermoGirato() ? "1" : "0");
}
bool vistaVede(float &dx, float &dy) {
  if (!accesaDa || !visto || millis() - visto > 900) return false;
  static uint32_t l; uint32_t now = millis(); float k = now - l > 1000 ? 1 : 1 - expf(-(float)(now - l) / 180.f); l = now;
  sx += (constrain(vx * .46f, -34.f, 34.f) - sx) * k; sy += (constrain((vy + 12) * .2f, -13.f, 13.f) - sy) * k; dx = sx; dy = sy; return true;
}
int vistaFatto() { int e = evento; evento = 0; return e; }
unsigned vistaAssente() {
  static int fretta = getenv("BUDDY_FRETTA") ? atoi(getenv("BUDDY_FRETTA")) : 1;   // solo per le prove
  return !accesaDa || presente || mai ? 0 : (millis() - max(visto, accesaDa)) * fretta;
}
void vistaIcona(float x, float y, float k, bool aperto, unsigned short c, unsigned short fondo) {
  if (aperto) {
    tft.drawArc(x, y + 5 * k, 11 * k, 9.4f * k, 125, 235, c, fondo); tft.drawArc(x, y - 5 * k, 11 * k, 9.4f * k, 305, 55, c, fondo); tft.fillCircle(x, y, 3.2f * k, c);
  } else {
    tft.drawArc(x, y - 6 * k, 11 * k, 9.4f * k, 305, 55, c, fondo);
    for (int i = -1; i <= 1; i++) tft.drawWideLine(x + i * 5 * k, y + (i ? 3.4f : 5) * k, x + i * 7.5f * k, y + (i ? 6.5f : 8.5f) * k, 1.4f * k, c);
  }
}
