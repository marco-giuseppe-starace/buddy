// Gli occhi di Buddy: accende la fotocamera davanti, cerca un viso e scrive solo la sua posizione.
//   occhi <girato 0|1>   scrive "F x y s q" (x,y da -100 a 100 visti da chi guarda lo schermo, s = grandezza %) oppure "N"
//   occhi spegni         toglie corrente alla fotocamera
//   occhi file.pgm       prova del riconoscitore su un'immagine
// Le immagini stanno solo in memoria, vengono sovrascritte di continuo e azzerate alla fine: mai su disco, mai in rete.
#include "viso.h"
#include <errno.h>
#include <signal.h>
#include <time.h>
#include <sys/file.h>
#include <sys/resource.h>
#include "zl10cam.h"
static volatile sig_atomic_t basta; static void fine(int) { basta = 1; }
static double ora() { timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec + t.tv_nsec * 1e-9; }
enum { W = 400, H = 300, ST = 3200, NERO = 64 }; static const uint32_t BUF = 0xbfa00000;
static uint8_t im[W * H]; static uint8_t *dma;
static bool corrente(int on) { FILE *f = fopen("/sys/module/zl10_occhi/parameters/acceso", "w"); if (!f) return false; bool ok = fprintf(f, "%d", on) > 0; return !fclose(f) && ok; }
static void spegni() {
  if (camReg()) {
    if (ispAcceso()) { R(bCam, 0x414) &= ~1u; usleep(150000); R(bCam, 0x0c) = 0; R(bCam, 0x04) = 0; ispReset(); csiAna(); csiGiu(); R(bSen, 0x300) &= ~0xa0000000u; }
    gpioOut(16, 0); gpioOut(49, 0); ispPower(0);
  }
  if (dma) memset(dma, 0, ST * 1200);
  corrente(0);
}
static bool accendi() {
  if (!corrente(1)) { fprintf(stderr, "occhi: manca il modulo zl10-occhi\n"); return false; }
  usleep(20000); if (!camReg() || !(dma = camMap(BUF, 0x400000)) || !ispPower(1)) return false;
  R(bPeri, 0x10) = 1u << 22; R(bCam, 0x150) = 0xffffffff; mclk(1); csiAna(); csi(14);
  if (!sensoreSu()) { fprintf(stderr, "occhi: il sensore non risponde\n"); return false; }
  sen(0x07, 1200 >> 8); sen(0x08, 1200 & 255);   // pausa lunga tra i fotogrammi: piu' luce, meno lavoro
  csi(14); ispReset(); mclk(1); R(bCam, 0x410) = 5; tg(1600, 1200);
  R(bCam, 0x10) = 1 << 16 | 1 | 1 << 8 | 1 << 12; R(bCam, 4) = 1; R(bCam, 0x18) = 0x30; R(bCam, 0x300) = BUF; R(bCam, 0x304) = 0;
  R(bCam, 0x308) = ST - 1; R(bCam, 0x30c) = 1199; R(bCam, 0x310) = ST | 3 << 16; R(bCam, 0x31c) = 0; R(bCam, 0x0c) = 1; R(bCam, 0x414) |= 1;
  return true;
}
// esposizione totale = righe * guadagno
static float espo = 1200, media; static float chiaro = 1;
static void esponi(float e) {
  static const int L[9] = {64, 92, 127, 183, 257, 369, 531, 750, 1092}; static const uint8_t A[9] = {0x73, 0x73, 0x73, 0x73, 0x73, 0x74, 0x74, 0x74, 0x75}, B[9] = {0xa2, 0xa2, 0xa2, 0xa2, 0xa3, 0xa3, 0xa3, 0xa3, 0xa4};
  espo = std::min(std::max(e, 8.f), 2380.f * 16); int righe = std::min(espo, 2380.f), g = 64 * std::max(1.f, espo / righe), k = 0; while (k < 8 && g >= L[k + 1]) k++;
  int d = 64 * g / L[k]; sen(0xfe, 0); sen(3, righe >> 8); sen(4, righe & 255); sen(0xb6, k); sen(0x20, A[k]); sen(0x22, B[k]); sen(0xb1, d >> 6); sen(0xb2, (d << 2) & 0xfc);
}
static void leggi(bool girato) {   // 1600x1200 -> 400x300, media di 4 punti, radice quadrata per schiarire le ombre
  static uint8_t lut[1024]; static float fatto = -1; static uint16_t riga[1600] __attribute__((aligned(16))); double tot = 0, peso = 0;
  if (fabsf(chiaro - fatto) > .02f * fatto || fatto < 0) { fatto = chiaro; for (int i = 0; i < 1024; i++) lut[i] = 255 * sqrtf(std::min(1.f, std::max(0, i - NERO) * chiaro / 959)); }
  for (int y = 0; y < H; y++) {
    memcpy(riga, dma + (y * 4 + 1) * ST, ST); uint8_t *o = im + (girato ? H - 1 - y : y) * W; uint32_t s = 0;
    for (int x = 0; x < W; x++) { const uint16_t *p = riga + x * 4; int v = ((p[0] & 1023) + (p[1] & 1023) + (p[2] & 1023) + (p[3] & 1023)) >> 2; s += v; o[girato ? W - 1 - x : x] = lut[v]; }
    float w = (girato ? H - y : y) > 60 ? 1 : .4f; tot += w * s / W; peso += w;   // il soffitto con la lampada conta meno
  }
  media = std::max(1.0, tot / peso - NERO);
}
int main(int c, char **v) {
  visoPronto();
  if (c > 1 && strstr(v[1], ".pgm")) {
    int w, h; FILE *f = fopen(v[1], "rb"); if (!f || fscanf(f, "P5 %d %d 255", &w, &h) != 2) return 1; fgetc(f); std::vector<uint8_t> b(w * h); if (fread(b.data(), 1, b.size(), f) != b.size()) return 1;
    std::vector<Viso> d; double t = ora(); visoCerca(b.data(), w, h, 36, std::min(w, h), d); t = ora() - t; for (auto &x : visoUnisci(d)) printf("%.0f %.0f %.0f %.1f\n", x.x, x.y, x.s, x.q); printf("%.1f ms\n", t * 1e3); return 0;
  }
  int blocco = open("/run/occhi.lock", O_CREAT | O_RDWR | O_CLOEXEC, 0600); if (flock(blocco, LOCK_EX | LOCK_NB)) { fprintf(stderr, "occhi: gia' in uso\n"); return 3; }
  if (c > 1 && !strcmp(v[1], "spegni")) { spegni(); return 0; }
  bool girato = c > 1 && atoi(v[1]), diario = c > 2; signal(SIGPIPE, SIG_IGN); for (int s : {SIGTERM, SIGINT, SIGHUP}) signal(s, fine);
  setpriority(PRIO_PROCESS, 0, 10);
  if (!accendi()) { spegni(); return 2; }
  esponi(espo); usleep(300000);
  std::vector<Viso> mem[4]; int n = 0, fermo = 0; uint32_t prima = ~0u; double visto = 0, diarioA = 0; Viso ult{0, 0, 0, 0};
  while (!basta) {
    double t0 = ora(); uint32_t fr = R(bCam, 0x44c) >> 16 & 255;
    if (fr == prima) { if (++fermo > 12) { fprintf(stderr, "occhi: la fotocamera si e' fermata\n"); break; } } else fermo = 0; prima = fr;
    leggi(girato); double t1 = ora();
    float r = 170 / media; chiaro = std::min(6.f, std::max(1.f, r)); if (n % 3 == 0 && (r > 1.15f || r < .87f)) esponi(espo * std::min(3.f, std::max(.3f, r)));
    auto &m = mem[n++ % 4]; m.clear(); visoCerca(im, W, H, 34, 290, m); double t2 = ora();
    std::vector<Viso> tutti; for (auto &k : mem) tutti.insert(tutti.end(), k.begin(), k.end());
    Viso b{0, 0, 0, 0}; for (auto &k : visoUnisci(tutti)) if (k.q > 60 && k.s * (ult.s && hypotf(k.x - ult.x, k.y - ult.y) < ult.s ? 1.4f : 1) > b.s) b = k;   // il piu' vicino, senza saltare da uno all'altro
    ult = b; if (b.s) visto = t2;
    char o[96]; int l = b.s ? snprintf(o, sizeof o, "F %.0f %.0f %.0f %.0f\n", 100 - b.x * 200 / W, b.y * 200 / H - 100, b.s * 100 / H, b.q) : snprintf(o, sizeof o, "N\n");
    if (write(1, o, l) != l) break;
    if (diario && t2 - diarioA > 1) { diarioA = t2; fprintf(stderr, "fr %x media %.0f espo %.0f lettura %.0f ms ricerca %.0f ms\n", fr, media, espo, (t1 - t0) * 1e3, (t2 - t1) * 1e3); }
    double resta = (t2 - visto < 5 ? .16 : .3) - (ora() - t0); if (resta > 0) usleep(resta * 1e6);
  }
  memset(im, 0, sizeof im); spegni(); return 0;
}
