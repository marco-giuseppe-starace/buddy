// Fa girare il programma della schedina ESP32 su Linux: orologio, collegamento col PC, tocco, schermo, impostazioni.
// Il collegamento e' una porta TCP solo locale (127.0.0.1): il PC ci arriva attraverso SSH, che cifra e controlla le chiavi.
#include <Arduino.h>
#include <Preferences.h>
#include "voce.h"
#include "vista.h"
#include "cura.h"
#include "funzioni.h"
#include <TFT_eSPI.h>
#include <XPT2046_Touchscreen.h>
#include "ble_bridge.h"
#include <arpa/inet.h>
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <ifaddrs.h>
#include <linux/fb.h>
#include <linux/input.h>
#include <net/if.h>
#include <poll.h>
#include <termios.h>
#include <signal.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <time.h>
#include <atomic>
#include <thread>
#include <unistd.h>

extern TFT_eSPI tft;
extern int dirty0, dirty1;
void setup();
void loop();
SerialPort Serial;
EspClass ESP;

static const char *env(const char *k, const char *d) { const char *v = getenv(k); return v && *v ? v : d; }

// ---------- tempo e numeri ----------
uint32_t millis() {
  static time_t zero = 0;
  timespec t; clock_gettime(CLOCK_MONOTONIC, &t);
  if (!zero) zero = t.tv_sec - 1;
  return (uint32_t)((t.tv_sec - zero) * 1000 + t.tv_nsec / 1000000);
}
long random(long hi) { return hi > 0 ? rand() % hi : 0; }
long random(long lo, long hi) { return hi > lo ? lo + rand() % (hi - lo) : lo; }
long map(long x, long a, long b, long c, long d) { return (x - a) * (d - c) / (b - a) + c; }
unsigned EspClass::getFreeHeap() { return (unsigned)sysconf(_SC_AVPHYS_PAGES) * 4096u; }

// ---------- schermo ----------
constexpr int PW = 800, PH = 1280;          // pannello, in verticale
static uint16_t *fb; static int stride = PW; // in pixel
static bool flip, dark; static Preferences scr;
static int marginX, marginY; static uint32_t volBar;   // quando e' comparsa la barra del volume

static void openScreen() {
  const char *path = env("BUDDY_FB", "/dev/fb0");
  int fd = open(path, O_RDWR | O_CLOEXEC);
  if (fd < 0) { perror(path); exit(1); }
  fb_var_screeninfo v; fb_fix_screeninfo x;
  if (!ioctl(fd, FBIOGET_VSCREENINFO, &v) && !ioctl(fd, FBIOGET_FSCREENINFO, &x)) {
    if (v.xres != PW || v.yres != PH || v.bits_per_pixel != 16) { fprintf(stderr, "schermo inatteso %ux%ux%u\n", v.xres, v.yres, v.bits_per_pixel); exit(1); }
    stride = x.line_length / 2;
  }
  fb = (uint16_t *)mmap(nullptr, stride * 2 * PH, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
  if (fb == MAP_FAILED) { perror("mmap"); exit(1); }
  memset(fb, 0, stride * 2 * PH);
  scr.begin("schermo");
  flip = scr.getInt("girato", 1);  // 1 = cavo in alto
}
static void retroLati(int y0, int y1); void retroChiudi();
bool schermoGirato() { return flip; }
void giraSchermo() {
  vistaRiparti();
  flip = !flip;
  scr.putInt("girato", flip);
  volBar = 0;
  memset(fb, 0, stride * 2 * PH);
  dirty0 = 0; dirty1 = tft.bh; retroLati(0, PW);
}
// Ruota di 90 gradi le righe cambiate, a strisce per non affaticare la memoria.
static void flush() {
  if (dark || dirty1 <= dirty0) return;
  int y0 = dirty0, y1 = min(dirty1, tft.bh), w = tft.bw;
  dirty0 = 1 << 30; dirty1 = -1;
  for (int s = y0; s < y1; s += 32) {
    int e = min(s + 32, y1);
    for (int x = 0; x < w; x++) {
      const uint16_t *src = &tft.b16[s * w + x];
      int lx = marginX + x;
      if (flip) { uint16_t *d = fb + (PH - 1 - lx) * stride + marginY + s; for (int y = s; y < e; y++, src += w) *d++ = *src; }
      else { uint16_t *d = fb + lx * stride + (PW - 1 - marginY - s); for (int y = s; y < e; y++, src += w) *d-- = *src; }
    }
  }
}
#include "retro.inc"
// Al massimo vero lo schermo consuma piu' di quanto arriva dalla porta USB del PC: 100% = 190 su 255, meno se la batteria e' bassa.
static int lightCap = 190, lastDuty = 255;
void ledcWrite(int, int duty) {
  lastDuty = duty;
  static std::string file; static int top = -1;
  if (top < 0) {
    top = 0;
    if (DIR *d = opendir("/sys/class/backlight")) {
      while (dirent *e = readdir(d)) if (e->d_name[0] != '.') file = std::string("/sys/class/backlight/") + e->d_name + "/";
      closedir(d);
    }
    if (file.size()) if (FILE *f = fopen((file + "max_brightness").c_str(), "r")) { if (fscanf(f, "%d", &top) != 1) top = 0; fclose(f); }
  }
  if (top > 0) if (FILE *f = fopen((file + "brightness").c_str(), "w")) { fprintf(f, "%d", duty ? max(1, duty * lightCap / 255 * top / 255) : 0); fclose(f); }
  dark = duty == 0;  // spento = anche nero, se la luce non si puo' regolare
  if (dark) memset(fb, 0, stride * 2 * PH);
  else { dirty0 = 0; dirty1 = tft.bh; retroLati(); }
}

// ---------- tocco ----------
static int tfd = -1; static bool down; static int rx, ry; static input_absinfo ax, ay;
static bool newTap;  // un tocco cortissimo non va perso tra due letture

static void openTouch() {
  for (int i = 0; i < 16; i++) {
    std::string p = "/dev/input/event" + std::to_string(i);
    int fd = open(p.c_str(), O_RDONLY | O_NONBLOCK | O_CLOEXEC);
    if (fd < 0) continue;
    if (!ioctl(fd, EVIOCGABS(ABS_MT_POSITION_X), &ax) && !ioctl(fd, EVIOCGABS(ABS_MT_POSITION_Y), &ay) && ax.maximum > ax.minimum && ay.maximum > ay.minimum) {
      ioctl(fd, EVIOCGRAB, 1);
      tfd = fd;
      return;
    }
    close(fd);
  }
}
// Tasto di accensione: tocco breve = pulsante BOOT della schedina (sveglia lo schermo o apre il Menu), 3 secondi = spegne.
static int kfd = -1, vfd = -1; static int held; static uint32_t heldAt; static bool keyDown, keyTap; static uint32_t keyAt;
static void openKey() {
  for (int i = 0; i < 16; i++) {
    std::string p = "/dev/input/event" + std::to_string(i);
    int fd = open(p.c_str(), O_RDONLY | O_NONBLOCK | O_CLOEXEC);
    if (fd < 0) continue;
    uint8_t bits[KEY_MAX / 8 + 1] = {};
    if (ioctl(fd, EVIOCGBIT(EV_KEY, sizeof bits), bits) > 0 && bits[KEY_POWER / 8] >> (KEY_POWER % 8) & 1) { kfd = fd; continue; }
    if (bits[KEY_VOLUMEDOWN / 8] >> (KEY_VOLUMEDOWN % 8) & 1) { vfd = fd; continue; }
    close(fd);
  }
}
static void volKey(const input_event &e) {
  if (e.type != EV_KEY || e.value == 2 || (e.code != KEY_VOLUMEUP && e.code != KEY_VOLUMEDOWN)) return;
  int d = e.code == KEY_VOLUMEUP ? -1 : 1;   // sul ZL10 i due nomi sono scambiati (verificato nel kernel Android)
  if (e.value) { held = d * 2; heldAt = millis(); } else if (held * d == 1) held = 0; else if (held) held = d * 3;   // 2 = da fare, 1 = tenuto, 3 = da fare e gia' lasciato
}
int digitalRead(int) {
  if (kfd < 0) return HIGH;
  input_event e;
  while (::read(kfd, &e, sizeof e) == sizeof e) {
    volKey(e);
    if (e.type == EV_KEY && e.code == KEY_POWER) {
      if (e.value == 1) { keyDown = true; keyAt = millis(); }
      else if (!e.value) { keyTap = keyDown; keyDown = false; }
    }
  }
  if (keyDown && millis() - keyAt > 3000) { keyDown = false; ledcWrite(0, 0); if (system("poweroff")) {} }
  bool r = keyTap; keyTap = false;
  return r ? LOW : HIGH;
}
static void pollTouch() {
  static uint32_t retry = 0;
  if (tfd < 0) { if (millis() > retry) { retry = millis() + 2000; openTouch(); } return; }
  input_event e[32]; int n;
  static int slot = 0; 
  while ((n = ::read(tfd, e, sizeof e)) > 0)
    for (int i = 0; i < n / (int)sizeof *e; i++) {
      if (e[i].type == EV_KEY && e[i].code == BTN_TOUCH) { down = e[i].value; if (down) newTap = true; }
      if (e[i].type != EV_ABS) continue;
      if (e[i].code == ABS_MT_SLOT) slot = e[i].value;
      if (slot) continue;  // conta solo il primo dito
      if (e[i].code == ABS_MT_POSITION_X) rx = e[i].value;
      if (e[i].code == ABS_MT_POSITION_Y) ry = e[i].value;
    }
  if (n < 0 && errno != EAGAIN && errno != EINTR) { close(tfd); tfd = -1; down = false; }
}
bool XPT2046_Touchscreen::touched() { pollTouch(); bool r = down || newTap; newTap = false; return r; }
// Calibrazione: x = a*rx + b*ry + c (e lo stesso per y), in pixel del pannello verticale
static float cal[6]; static bool calOk; static Preferences tocco;
static void rawPx(float &u, float &v) {
  u = (float)(rx - ax.minimum) / (ax.maximum - ax.minimum) * PW; v = (float)(ry - ay.minimum) / (ay.maximum - ay.minimum) * PH;
}
static void loadCal() {
  tocco.begin("tocco");
  calOk = sscanf(tocco.getString("cal", "").c_str(), "%f %f %f %f %f %f", cal, cal + 1, cal + 2, cal + 3, cal + 4, cal + 5) == 6;
  if (!calOk) { const float d[6] = {1, 0, 0, 0, 1, 0}; memcpy(cal, d, sizeof cal); }
}
static float dfx, dfy; static bool dfin; static uint32_t margA; static int margY;
static void logico(float &lx, float &ly) {   // dito in punti dello schermo com'e' girato adesso
  float u, v; rawPx(u, v); float px = cal[0] * u + cal[1] * v + cal[2], py = cal[3] * u + cal[4] * v + cal[5];
  lx = flip ? PH - 1 - py : py; ly = flip ? px : PW - 1 - px;
}
bool dito(float &x, float &y) { if (dfin) { x = dfx; y = dfy; return true; } if (!down) return false; float a, b; logico(a, b); x = (a - marginX) / SC; y = (b - marginY) / SC; return true; }
void ditoFintoA(float x, float y) { if (x == -1000) { margA = millis() | 1; margY = y; return; } dfin = x >= 0; dfx = x; dfy = y; }
int toccoMargine() { return margA && (int32_t)(millis() - margA) < 100 ? margY : -1; }
void margine(uint16_t *px, int w, int h, bool visibile) {   // fascia nera a sinistra dello schermo
  if (dark) return; int passo = w; w = visibile ? min(w, marginX) : marginX; if (!visibile) h = PW;
  for (int x = 0; x < w; x++) for (int y = 0; y < min(h, PW); y++) fb[(flip ? PH - 1 - x : x) * stride + (flip ? y : PW - 1 - y)] = visibile ? px[y * passo + x] : 0;
}
TS_Point XPT2046_Touchscreen::getPoint() {
  float u, v; rawPx(u, v);
  float px = cal[0] * u + cal[1] * v + cal[2], py = cal[3] * u + cal[4] * v + cal[5];
  float lx = flip ? PH - 1 - py : py, ly = flip ? px : PW - 1 - px;
  float x = constrain((lx - marginX) / SC, 0.0f, 319.0f), y = constrain((ly - marginY) / SC, 0.0f, 239.0f);
  margA = lx < marginX - 6 ? millis() | 1 : 0; margY = y;
  // il programma si aspetta i valori grezzi del tocco della schedina
  return {(int)ceilf(200 + x * 3500 / 319), (int)ceilf(240 + y * 3560 / 239), 1000};
}

// ---------- collegamento col PC ----------
static std::atomic<bool> relink{false};
static int lfd = -1, cfd = -1, ufd = -1; static std::string in; static size_t at;
static void drop() { if (cfd >= 0) close(cfd); cfd = -1; in.clear(); at = 0; }
void chiudi() { drop(); }
void SerialPort::begin(int) {
  lfd = socket(AF_INET, SOCK_STREAM | SOCK_NONBLOCK | SOCK_CLOEXEC, 0);
  int on = 1; setsockopt(lfd, SOL_SOCKET, SO_REUSEADDR, &on, sizeof on);
  sockaddr_in a{}; a.sin_family = AF_INET; a.sin_port = htons(atoi(env("BUDDY_PORT", "7333"))); a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
  if (bind(lfd, (sockaddr *)&a, sizeof a) || listen(lfd, 2)) { perror("porta"); exit(1); }
  // Il PC chiede "dove sei?" a tutta la rete e il tablet risponde: serve solo a trovarne l'indirizzo.
  ufd = socket(AF_INET, SOCK_DGRAM | SOCK_NONBLOCK | SOCK_CLOEXEC, 0);
  a.sin_port = htons(atoi(env("BUDDY_UDP", "7334"))); a.sin_addr.s_addr = htonl(INADDR_ANY);
  if (bind(ufd, (sockaddr *)&a, sizeof a)) perror("porta udp");
}
static void answerUdp() {
  char q[64]; sockaddr_in who; socklen_t wl = sizeof who;
  if (recvfrom(ufd, q, sizeof q, 0, (sockaddr *)&who, &wl) == 14 && !memcmp(q, "BUDDY-TABLET-?", 14))
  {
    sendto(ufd, "BUDDY-TABLET-!", 14, 0, (sockaddr *)&who, wl);
    // Se il PC continua a cercarmi ma il collegamento non arriva mai, il router ha perso la strada.
    static uint32_t first = 0, lastAsk = 0; uint32_t now = millis();
    if (cfd >= 0 || now - lastAsk > 40000) first = now;
    lastAsk = now;
    if (cfd < 0 && now - first > 9000) { relink = true; first = now; }
  }
}
int SerialPort::available() {
  int n = accept4(lfd, nullptr, nullptr, SOCK_NONBLOCK | SOCK_CLOEXEC);
  if (n >= 0) {  // vince l'ultimo arrivato; la riga vuota chiude un eventuale pezzo rimasto a meta'
    drop(); cfd = n; in = "\n";
  }
  if (at < in.size()) return in.size() - at;
  in.clear(); at = 0;
  if (cfd < 0) return 0;
  char b[4096]; ssize_t r = recv(cfd, b, sizeof b, 0);
  if (r > 0) in.assign(b, r);
  else if (r == 0 || (errno != EAGAIN && errno != EINTR)) drop();
  return in.size();
}
int SerialPort::read() { return at < in.size() ? (uint8_t)in[at++] : -1; }
size_t SerialPort::write(const uint8_t *p, size_t n) {
  if (cfd < 0) return n;
  size_t done = 0; uint32_t t0 = millis();
  while (done < n) {
    ssize_t r = send(cfd, p + done, n - done, MSG_NOSIGNAL);
    if (r > 0) done += r;
    else if (errno == EAGAIN && millis() - t0 < 300) usleep(2000);
    else { drop(); break; }
  }
  return done;
}
void SerialPort::printf(const char *f, ...) {
  char b[512]; va_list a; va_start(a, f); int n = vsnprintf(b, sizeof b, f, a); va_end(a);
  if (n > 0) write((const uint8_t *)b, min(n, (int)sizeof b - 1));
}
String indirizzo() {  // mostrato sotto Buddy quando il PC non e' collegato
  String r("rete assente"); ifaddrs *l;
  if (getifaddrs(&l)) return r;
  for (ifaddrs *i = l; i; i = i->ifa_next)
    if (i->ifa_addr && i->ifa_addr->sa_family == AF_INET && !(i->ifa_flags & IFF_LOOPBACK)) {
      char b[32]; inet_ntop(AF_INET, &((sockaddr_in *)i->ifa_addr)->sin_addr, b, sizeof b); r = String(b);
    }
  freeifaddrs(l);
  return r;
}

// ---------- calibrazione del tocco ----------
void showPage(int p);
static bool solve3(double m[3][4], float *o) {
  for (int i = 0; i < 3; i++) {
    int k = i; for (int j = i + 1; j < 3; j++) if (fabs(m[j][i]) > fabs(m[k][i])) k = j;
    if (fabs(m[k][i]) < 1e-6) return false;
    for (int q = 0; q < 4; q++) std::swap(m[i][q], m[k][q]);
    for (int j = 0; j < 3; j++) if (j != i) { double f = m[j][i] / m[i][i]; for (int q = i; q < 4; q++) m[j][q] -= f * m[i][q]; }
  }
  for (int i = 0; i < 3; i++) o[i] = m[i][3] / m[i][i];
  return true;
}
// Minimi quadrati sui punti toccati; errore massimo accettato in pixel.
static bool fitCal(const float (*raw)[2], const float (*want)[2], int n, float *out, float &worst) {
  for (int ax2 = 0; ax2 < 2; ax2++) {
    double m[3][4] = {};
    for (int i = 0; i < n; i++) { double b[3] = {raw[i][0], raw[i][1], 1}; for (int r = 0; r < 3; r++) { for (int q = 0; q < 3; q++) m[r][q] += b[r] * b[q]; m[r][3] += b[r] * want[i][ax2]; } }
    if (!solve3(m, out + ax2 * 3)) return false;
  }
  worst = 0;
  for (int i = 0; i < n; i++) {
    float x = out[0] * raw[i][0] + out[1] * raw[i][1] + out[2] - want[i][0], y = out[3] * raw[i][0] + out[4] * raw[i][1] + out[5] - want[i][1];
    worst = max(worst, hypotf(x, y));
  }
  return worst < 45;
}
static void cross(float x, float y, uint16_t c) { tft.fillRect(x - 11, y - .5f, 23, 2, c); tft.fillRect(x - .5f, y - 11, 2, 23, c); tft.drawCircle(x, y, 7, c); }
static int finto;   // dito simulato dalle prove (TIENI;1 / TIENI;0)
void ditoFinto(int v) { finto = v; }
bool ditoGiu() { static uint32_t at = 0; if (down || finto) at = millis(); return at && millis() - at < 120; }
static void waitUp() { uint32_t t = millis(); while (millis() - t < 5000) { pollTouch(); if (!down) break; delay(10); } newTap = false; }
void calibra() {
  static const float P[5][2] = {{20, 20}, {299, 20}, {299, 219}, {20, 219}, {160, 120}};
  float raw[5][2], want[5][2], out[6], worst = 0; const char *msg = "Tocca il centro di ogni croce";
  waitUp(); retroChiudi();
  for (int tries = 0; tries < 3; tries++) {
    for (int i = 0; i < 5; i++) {
      tft.fillScreen(TFT_BLACK);
      tft.setTextDatum(MC_DATUM); tft.setTextColor(TFT_WHITE);
      tft.drawString(msg, 160, 70, 2);
      tft.setTextColor(0x9CF3); tft.drawString(String(i + 1) + " di 5", 160, 170, 2);
      cross(P[i][0], P[i][1], TFT_YELLOW);
      double su = 0, sv = 0; int n = 0; uint32_t t0 = millis(), press = 0;
      while (true) {
        pollTouch();
        if (down) {
          if (!press) press = millis();
          if (millis() - press > 60) { float u, v; rawPx(u, v); su += u; sv += v; n++; }
        } else if (press) { if (n >= 5) break; press = 0; su = sv = 0; n = 0; }
        if (millis() - t0 > 60000) { showPage(0); return; }  // nessuno risponde: lascia tutto com'era
        delay(8);
      }
      newTap = false;
      raw[i][0] = su / n; raw[i][1] = sv / n;
      float lx = marginX + (P[i][0] + .5f) * SC, ly = marginY + (P[i][1] + .5f) * SC;
      want[i][0] = flip ? ly : PW - 1 - ly; want[i][1] = flip ? PH - 1 - lx : lx;
      cross(P[i][0], P[i][1], TFT_GREEN); delay(250);
    }
    if (fitCal(raw, want, 5, out, worst)) {
      memcpy(cal, out, sizeof cal); calOk = true;
      char b[160]; snprintf(b, sizeof b, "%.5f %.5f %.2f %.5f %.5f %.2f", cal[0], cal[1], cal[2], cal[3], cal[4], cal[5]);
      tocco.putString("cal", b);
      fprintf(stderr, "calibrazione %s, errore %.1f px\n", b, worst);
      break;
    }
    msg = "Non torna: riproviamo, con calma";
  }
  waitUp();
  showPage(0);
}
void giraSchermo();
// Tasto "Gira": tocco breve = capovolge, tenuto premuto = calibra il tocco
void tastoGira() {
  uint32_t t = millis();
  while (down && millis() - t < 1500) { delay(10); pollTouch(); }
  if (down) calibra(); else giraSchermo();
}

// ---------- barra di stato: Wi-Fi, batteria, ora ----------
static std::atomic<int> wifiDbm{1};   // 1 = non collegato
static void netThread() {   // a parte, cosi' il disegno non si ferma mai
  uint32_t lastFix = 0;
  for (;;) {
    int v = 1; char b[160];
    if (FILE *f = popen("iw dev wlan0 link 2>/dev/null", "r")) { while (fgets(b, sizeof b, f)) sscanf(b, " signal: %d", &v); pclose(f); }
    wifiDbm = v;
    if (relink.exchange(false) && (!lastFix || millis() - lastFix > 45000)) {
      lastFix = millis();
      fprintf(stderr, "il PC mi cerca ma non arriva: ricollego il Wi-Fi\n");
      if (system("wpa_cli -p /run/wpa reassociate >/dev/null 2>&1")) {}
    }
    sleep(4);
  }
}
static int readInt(const char *p, int d) { if (FILE *f = fopen(p, "r")) { if (fscanf(f, "%d", &d) != 1) {} fclose(f); } return d; }
static std::string shown; static float level = -1; static uint32_t barAt;
// Lo schermo al 100% consuma circa 300 mA e il PC ne da' 450 in tutto: la luce massima segue la batteria, cosi' non arriva mai a zero.
static bool sparagno;
bool risparmio() { return sparagno; }   // batteria bassa: fotocamera spenta e disegni piu' lenti
static bool alMuro() {   // caricatore da muro: corrente si', computer no
  static std::string p;
  if (p.empty()) { p = env("BUDDY_UDC", ""); if (p.empty()) if (DIR *d = opendir("/sys/class/udc")) { while (dirent *e = readdir(d)) if (e->d_name[0] != '.') p = std::string("/sys/class/udc/") + e->d_name + "/state"; closedir(d); } }
  char b[32] = ""; if (FILE *f = p.empty() ? nullptr : fopen(p.c_str(), "r")) { if (!fgets(b, sizeof b, f)) b[0] = 0; fclose(f); }
  return readInt(env("BUDDY_CORRENTE", "/sys/class/power_supply/charger/online"), 0) > 0 && b[0] && strncmp(b, "configured", 10);
}
static void regolaConsumi() {
  bool muro = alMuro(); float a = muro ? 5 : 15, b = muro ? 25 : 65, basso = muro ? 80 : 25;   // da a% a b% la luce sale fino al massimo
  int cap = lrintf(basso + (190 - basso) * constrain((level - a) / (b - a), 0.f, 1.f));
  if (notte() && curaVista()) cap = min(cap, 22);   // di notte dorme quasi al buio
  if (abs(cap - lightCap) >= 4 || (cap == 190 && lightCap != 190)) { lightCap = cap; if (!dark) ledcWrite(0, lastDuty); }
  if (getenv("BUDDY_DIARIO")) fprintf(stderr, "luce %d ", lightCap);
  float giu = muro ? 8 : 30, su = muro ? 12 : 38; sparagno = level < (sparagno ? su : giu);
}
void barraStato(bool compact) {
  static bool was = true, plugged = false; static uint32_t readAt = 0;
  if (!readAt || millis() - readAt > 5000) {
    readAt = millis();
    int p = readInt(env("BUDDY_BAT", "/sys/class/power_supply/battery/capacity"), -1);
    plugged = readInt(env("BUDDY_CORRENTE", "/sys/class/power_supply/charger/online"), 0) > 0;
    if (p >= 0) level = level < 0 ? p : level + (p - level) * 0.08f;  // la stima salta con la luminosita': la rende calma
    if (p >= 0) regolaConsumi();
  }
  time_t t = time(nullptr); tm l; localtime_r(&t, &l); char clock[8]; strftime(clock, sizeof clock, "%H:%M", &l);
  int db = wifiDbm, bars = db > 0 ? 0 : db > -60 ? 3 : db > -72 ? 2 : 1, pct = level < 0 ? -1 : (int)(level + .5f);
  bool pc = cfd >= 0;
  bool vede = compact && vistaAccesa();
  char sig[64]; snprintf(sig, sizeof sig, "%d %s %d %d %d %d %d", compact, clock, bars, pct, plugged, pc, vede);
  barAt = millis();
  if (shown == sig) return;
  shown = sig; was = compact; (void)was;
  float wx, by, bx;  // centro Wi-Fi, alto della riga, sinistra della batteria
  if (compact) { tft.fillRect(222, 0, 98, 22, TFT_BLACK); wx = 231; by = 5; bx = 243; }
  else { tft.fillRect(266, 0, 54, 40, TFT_BLACK); wx = 276; by = 24; bx = 290; }
  static bool spia = false; if (compact && (vede || spia)) { tft.fillRect(196, 0, 26, 22, TFT_BLACK); if (vede) vistaIcona(209, 11, .9f, true, TFT_CYAN, TFT_BLACK); }  // spia: la fotocamera e' accesa
  spia = vede;
  tft.setTextDatum(TR_DATUM); tft.setTextColor(TFT_WHITE);
  tft.drawString(clock, 314, compact ? 4 : 3, 2);
  // Wi-Fi: verde = PC collegato, bianco = solo rete, rosso barrato = niente rete
  uint16_t on = !bars ? 0x7800 : pc ? TFT_GREEN : TFT_WHITE;
  float wy = by + 11;
  tft.fillCircle(wx, wy - 1, 1, on);
  tft.drawArc(wx, wy, 5, 4, 135, 225, bars >= 2 || !bars ? on : 0x4208, 0);
  tft.drawArc(wx, wy, 9, 8, 135, 225, bars >= 3 || !bars ? on : 0x4208, 0);
  if (!bars) tft.drawWideLine(wx - 7, by, wx + 7, by + 11, 1.6f, TFT_RED);
  // Batteria: riempimento con la percentuale dentro; il fulmine sta a destra, cosi' non copre il numero
  uint16_t c = pct < 0 ? 0x7BEF : pct <= 15 ? 0xB000 : pct <= 30 ? 0xB2A0 : 0x0480;   // scuri, per leggere il bianco
  tft.drawRoundRect(bx, by, 22, 12, 2, TFT_WHITE);
  tft.fillRect(bx + 22, by + 4, 2, 4, TFT_WHITE);
  if (pct > 0) tft.fillRect(bx + 1.2f, by + 1.2f, 19.6f * min(pct, 100) / 100.0f, 9.6f, c);
  if (pct >= 0) { tft.setTextDatum(MC_DATUM); tft.setTextColor(TFT_WHITE); tft.drawString(String(min(pct, 100)), bx + 11, by + 6, 1); }
  if (plugged) {
    float x = bx + (compact ? 28 : 27), y = by + 6, k = compact ? .8f : .7f;
    tft.fillTriangle(x + k, y - 6 * k, x - 4 * k, y + k, x + k, y + k, TFT_YELLOW);
    tft.fillTriangle(x - k, y + 6 * k, x + 4 * k, y - k, x - k, y - k, TFT_YELLOW);
  }
}
// ---------- volume: tasti di lato e barra nel bordo nero a destra dello schermo ----------
static void bordo(int x0, int y0, int x1, int y1, uint16_t c) {
  for (int x = x0; x < x1; x++) for (int y = y0; y < y1; y++) fb[(flip ? PH - 1 - x : x) * stride + (flip ? y : PW - 1 - y)] = c;
}
void barraVolume() {
  if (dark) return;
  int v = voceVolume(), x = PH - 82; volBar = millis();
  bordo(x - 8, 118, x + 64, 690, 0x2104); bordo(x - 5, 121, x + 61, 687, 0);
  for (int i = 0; i < 10; i++) bordo(x + 4, 580 - i * 50, x + 52, 620 - i * 50, i < v ? (i > 7 ? TFT_ORANGE : TFT_GREEN) : 0x2104);
  uint16_t c = v ? TFT_WHITE : TFT_RED;                     // altoparlante
  bordo(x + 12, 646, x + 22, 662, c); for (int i = 0; i < 14; i++) bordo(x + 22 + i, 646 - i, x + 23 + i, 662 + i, c);
  if (!v) for (int i = 0; i < 44; i++) bordo(x + 6 + i, 632 + i, x + 10 + i, 635 + i, TFT_RED);
}
bool tastiVolume() {
  input_event e; if (vfd >= 0) while (::read(vfd, &e, sizeof e) == sizeof e) volKey(e);
  if (volBar && millis() - volBar > 1800) { volBar = 0; if (retro) retroLati(); else if (!dark) bordo(PH - 90, 118, PH - 18, 690, 0); }
  bool go = abs(held) >= 2; if (abs(held) == 1 && millis() - heldAt > 450) { go = true; heldAt = millis() - 250; }
  if (!go) return false;
  int d = held > 0 ? 1 : -1; held = abs(held) == 3 ? 0 : d;
  voceImposta(voceVolume() + d); barraVolume(); voce(V_PLIN, true);
  return true;
}
void barraNuova(bool compact) { shown.clear(); barraStato(compact); }
void barraTempo(bool compact) { if (millis() - barAt > 1000) barraStato(compact); }

#include "funzioni.inc"
#include "scrivania.inc"
#include "registro.inc"

// ---------- impostazioni ----------
void Preferences::begin(const char *name) {
  std::string dir = env("BUDDY_DIR", "/var/lib/buddy"); mkdir(dir.c_str(), 0755);
  file = dir + "/" + name;
  if (FILE *f = fopen(file.c_str(), "r")) {
    char b[512];
    while (fgets(b, sizeof b, f)) { b[strcspn(b, "\n")] = 0; if (char *q = strchr(b, '=')) { *q = 0; m[b] = q + 1; } }
    fclose(f);
  }
}
void Preferences::save() {
  std::string t = file + ".nuovo"; FILE *f = fopen(t.c_str(), "w");
  if (!f) return;
  for (auto &i : m) fprintf(f, "%s=%s\n", i.first.c_str(), i.second.c_str());
  bool ok = !fflush(f) && !fsync(fileno(f)); ok = !fclose(f) && ok;
  if (ok) rename(t.c_str(), file.c_str());
}

// ---------- Bluetooth: sul tablet non c'e', i dati arrivano dal PC ----------
void bleInit(const char *) {}
bool bleConnected() { return cfd >= 0; }
bool bleSecure() { return false; }
uint32_t blePasskey() { return 0; }
void bleClearBonds() {}
size_t bleAvailable() { return 0; }
int bleRead() { return -1; }
size_t bleWrite(const uint8_t *, size_t n) { return cfd >= 0 ? n : 0; }

void delay(uint32_t ms) { answerUdp(); retroGiro(); flush(); usleep(ms * 1000); }

// "buddy ponte": unisce la porta USB o la sessione SSH al programma, e finisce appena cade uno dei due lati
static int ponte() {
  int s = socket(AF_INET, SOCK_STREAM, 0);
  sockaddr_in a{}; a.sin_family = AF_INET; a.sin_port = htons(atoi(env("BUDDY_PORT", "7333"))); a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
  if (connect(s, (sockaddr *)&a, sizeof a)) return 1;
  pollfd p[2] = {{0, POLLIN, 0}, {s, POLLIN, 0}}; char b[4096];
  for (;;) {
    if (poll(p, 2, -1) < 0) return 1;
    for (int i = 0; i < 2; i++) {
      if (!p[i].revents) continue;
      ssize_t n = ::read(p[i].fd, b, sizeof b), k = 0, w;
      if (n <= 0) return 0;
      while (k < n) { if ((w = ::write(i ? 1 : s, b + k, n - k)) <= 0) return 0; k += w; }
    }
  }
}

// "buddy usb": sta sulla porta USB al posto della shell. Inoltra le righe al programma e si ricollega da solo.
// La shell si apre solo con la riga esatta MANUTENZIONE: niente di cio' che manda il monitor puo' diventare un comando.
static int usb() {
  termios old, raw;
  if (!tcgetattr(0, &old)) { raw = old; cfmakeraw(&raw); tcsetattr(0, TCSANOW, &raw); }
  sockaddr_in a{}; a.sin_family = AF_INET; a.sin_port = htons(atoi(env("BUDDY_PORT", "7333"))); a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
  int s = -1; std::string row; char b[2048]; uint32_t tried = 0;
  for (;;) {
    pollfd p[2] = {{0, POLLIN, 0}, {s, POLLIN, 0}};
    if (poll(p, s >= 0 ? 2 : 1, -1) < 0) return 1;
    if (p[0].revents) {
      ssize_t n = ::read(0, b, sizeof b);
      if (n <= 0) return 0;
      for (ssize_t i = 0; i < n; i++) {
        if (b[i] == '\n' || b[i] == '\r') {
          if (row == "MANUTENZIONE") {
            if (s >= 0) close(s);
            tcsetattr(0, TCSANOW, &old);
            execl("/bin/sh", "-sh", (char *)nullptr);
            return 1;
          }
          row.clear();
        } else if (row.size() < 32) row += b[i];
      }
      if (s < 0 && (!tried || millis() - tried > 1000)) {  // solo se il PC sta parlando
        tried = millis(); s = socket(AF_INET, SOCK_STREAM | SOCK_CLOEXEC, 0);
        if (connect(s, (sockaddr *)&a, sizeof a)) { close(s); s = -1; }
      }
      if (s >= 0 && send(s, b, n, MSG_NOSIGNAL) != n) { close(s); s = -1; }
    }
    if (s >= 0 && p[1].fd == s && p[1].revents) {
      ssize_t n = ::read(s, b, sizeof b);
      if (n <= 0) { close(s); s = -1; continue; }
      if (::write(1, b, n) < 0) return 0;
    }
  }
}

int voceProva(const char *, const char *);
int main(int argc, char **argv) {
  signal(SIGPIPE, SIG_IGN);
  if (argc > 1 && !strcmp(argv[1], "ponte")) return ponte();
  if (argc > 1 && !strcmp(argv[1], "usb")) return usb();
  if (argc > 1 && !strcmp(argv[1], "leggi")) return configLeggi();
  if (argc > 1 && !strcmp(argv[1], "imposta")) return configImposta();
  if (argc > 3 && !strcmp(argv[1], "pappagallo")) return voceProva(argv[2], argv[3]);
  if (argc > 2 && !strcmp(argv[1], "voce")) return voceFile(argv[2]);
  srand(time(nullptr) ^ getpid());
  marginX = (PH - (int)lrintf(320 * SC)) / 2; marginY = (PW - (int)lrintf(240 * SC)) / 2;
  setenv("TZ", "CET-1CEST,M3.5.0,M10.5.0/3", 0); tzset();
  openScreen();
  openKey();
  loadCal();
  openTouch();
  std::thread(netThread).detach(); scrivaniaAvvia();
  setup();
  if (!calOk && tfd >= 0) calibra();
  for (;;) loop();
}
