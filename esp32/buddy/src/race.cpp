// Gara notturna in stile autoradio anni 2000: piccolo motore 3D a poligoni piatti
// disegnato nello stesso sprite a 4 bit della faccia.
#include "claude.h"
#include <TFT_eSPI.h>

extern TFT_eSPI tft;
extern TFT_eSprite canvas;

struct V3 { float x, y, z; };
constexpr int W = FACE_W, H = FACE_H, HUD_Y = 158;
constexpr float NEAR_Z = 0.4f, ROAD = 6.0f;
enum { SKY, ASPHALT, GROUND, BL1, BL2, BL3, BL4, CYAN_, WHITE_, R1, R2, R3, SMOKE1, SMOKE2, LAMP, ORANGE_ };
static const uint8_t RGB[16][3] = {
  {0, 2, 14}, {14, 22, 48}, {0, 9, 26}, {0, 36, 92}, {0, 66, 150}, {0, 104, 205}, {10, 155, 240}, {80, 215, 255},
  {215, 248, 255}, {105, 0, 24}, {205, 12, 40}, {255, 85, 90}, {52, 62, 92}, {120, 138, 175}, {255, 238, 165}, {255, 150, 0}};

static uint8_t *px;

// ---------- riempimento ----------
static inline void dot(int x, int y, uint8_t c) {
  if ((unsigned)x >= (unsigned)W || (unsigned)y >= (unsigned)H) return;
  uint8_t &b = px[y * (W / 2) + (x >> 1)];
  b = x & 1 ? (b & 0xF0) | c : (b & 0x0F) | c << 4;
}
static void span(int x0, int x1, int y, uint8_t c, bool dither) {
  if ((unsigned)y >= (unsigned)H) return;
  x0 = max(x0, 0); x1 = min(x1, W - 1);
  if (x0 > x1) return;
  if (dither) {
    for (int x = x0 + ((x0 + y) & 1); x <= x1; x += 2) dot(x, y, c);
    return;
  }
  if (x0 & 1) dot(x0++, y, c);
  if (x0 <= x1 && !(x1 & 1)) dot(x1--, y, c);
  if (x0 < x1) memset(px + y * (W / 2) + (x0 >> 1), c * 17, (x1 - x0 + 1) / 2);
}
static void fillPoly(const float *X, const float *Y, int n, uint8_t c, bool dither) {
  float lo = 1e9f, hi = -1e9f;
  for (int i = 0; i < n; i++) { lo = min(lo, Y[i]); hi = max(hi, Y[i]); }
  int y0 = max(0, (int)ceilf(max(lo, -1.0f) - 0.5f)), y1 = min(H - 1, (int)floorf(min(hi, (float)H) - 0.5f));
  for (int y = y0; y <= y1; y++) {
    float yy = y + 0.5f, a = 1e9f, b = -1e9f;
    for (int i = 0, j = n - 1; i < n; j = i++) {
      if ((Y[i] <= yy) == (Y[j] <= yy)) continue;
      float x = X[i] + (yy - Y[i]) * (X[j] - X[i]) / (Y[j] - Y[i]);
      a = min(a, x); b = max(b, x);
    }
    if (a <= b) span((int)constrain(a + 0.5f, -1.0f, 400.0f), (int)constrain(b - 0.5f, -2.0f, 400.0f), y, c, dither);
  }
}
static void puff(int cx, int cy, int r, uint8_t c) {
  for (int y = -r; y <= r; y++) {
    int w = sqrtf(r * r - y * y);
    span(cx - w, cx + w, cy + y, c, true);
  }
}

// ---------- telecamera ----------
static V3 cam;
static float sy, cy_, sp, cp, focal = 190, camYaw, camPitch;

static void lookAt(V3 from, V3 to) {
  cam = from;
  float dx = to.x - from.x, dz = to.z - from.z;
  camYaw = atan2f(dx, dz);
  camPitch = atan2f(from.y - to.y, sqrtf(dx * dx + dz * dz));
  sy = sinf(camYaw); cy_ = cosf(camYaw); sp = sinf(camPitch); cp = cosf(camPitch);
}
static V3 toCam(V3 p) {
  float dx = p.x - cam.x, dy = p.y - cam.y, dz = p.z - cam.z;
  float z = dx * sy + dz * cy_;
  return {dx * cy_ - dz * sy, dy * cp + z * sp, z * cp - dy * sp};
}
static bool project(V3 p, float &x, float &y, float &z) {
  V3 q = toCam(p);
  z = q.z;
  if (q.z < NEAR_Z) return false;
  x = W / 2 + focal * q.x / q.z;
  y = H / 2 - focal * q.y / q.z;
  return true;
}
static void poly(const V3 *p, int n, uint8_t c, bool dither = false) {
  V3 q[8];
  float X[10], Y[10];
  int m = 0;
  for (int i = 0; i < n; i++) q[i] = toCam(p[i]);
  for (int i = 0, j = n - 1; i < n; j = i++) {
    bool in = q[i].z >= NEAR_Z, was = q[j].z >= NEAR_Z;
    if (in != was) {
      float t = (NEAR_Z - q[j].z) / (q[i].z - q[j].z);
      X[m] = W / 2 + focal * (q[j].x + t * (q[i].x - q[j].x)) / NEAR_Z;
      Y[m++] = H / 2 - focal * (q[j].y + t * (q[i].y - q[j].y)) / NEAR_Z;
    }
    if (in) {
      X[m] = W / 2 + focal * q[i].x / q[i].z;
      Y[m++] = H / 2 - focal * q[i].y / q[i].z;
    }
  }
  if (m >= 3) fillPoly(X, Y, m, c, dither);
}

// ---------- pista ----------
constexpr int N = 160;
struct Node { float x, z, yaw, bend; };
static Node *track;
static float stepLen, lapLen;

static void rawTrack(float a, float &x, float &z) {
  float r = 62 * (1 + 0.27f * sinf(2 * a) + 0.17f * cosf(3 * a));
  x = r * cosf(a); z = r * sinf(a);
}
static float wrapPi(float a) { while (a > PI) a -= TWO_PI; while (a < -PI) a += TWO_PI; return a; }

static bool buildTrack() {
  if (track) return true;
  track = (Node *)malloc(sizeof(Node) * N);
  if (!track) return false;
  constexpr int M = 2000;
  float x0, z0, x, z;
  lapLen = 0;
  rawTrack(0, x0, z0);
  for (int i = 1; i <= M; i++) {
    rawTrack(TWO_PI * i / M, x, z);
    lapLen += hypotf(x - x0, z - z0);
    x0 = x; z0 = z;
  }
  stepLen = lapLen / N;
  float len = 0;
  int k = 0;
  rawTrack(0, x0, z0);
  for (int i = 1; i <= M && k < N; i++) {  // punti a distanza costante
    if (len >= k * stepLen) { track[k].x = x0; track[k++].z = z0; }
    rawTrack(TWO_PI * i / M, x, z);
    len += hypotf(x - x0, z - z0);
    x0 = x; z0 = z;
  }
  for (int i = 0; i < N; i++) {
    Node &a = track[(i + N - 1) % N], &b = track[(i + 1) % N];
    track[i].yaw = atan2f(b.x - a.x, b.z - a.z);
  }
  for (int i = 0; i < N; i++)
    track[i].bend = wrapPi(track[(i + 2) % N].yaw - track[(i + N - 2) % N].yaw) / (4 * stepLen);
  return true;
}
static Node at(float s) {
  s = fmodf(s, lapLen);
  if (s < 0) s += lapLen;
  int i = min((int)(s / stepLen), N - 1);
  float t = s / stepLen - i;
  const Node &a = track[i], &b = track[(i + 1) % N];
  return {a.x + (b.x - a.x) * t, a.z + (b.z - a.z) * t, a.yaw + wrapPi(b.yaw - a.yaw) * t, a.bend + (b.bend - a.bend) * t};
}
static V3 beside(const Node &n, float side, float y = 0) {  // side > 0 = destra
  return {n.x + cosf(n.yaw) * side, y, n.z - sinf(n.yaw) * side};
}

// ---------- auto ----------
struct Car { float s, lane, slide; V3 pos; float yaw; };
static Car car[2] = {{0, -2.1f, 0}, {9, 2.1f, 0}};

static void drawCar(const Car &c, bool red, bool flash) {
  static const float PZ[8] = {2.15f, 2.1f, 0.95f, 0.15f, -0.95f, -1.7f, -2.1f, -2.05f};
  static const float PY[8] = {0.22f, 0.55f, 0.80f, 1.20f, 1.20f, 0.90f, 0.86f, 0.25f};
  static const float PX[8] = {0.86f, 0.90f, 0.92f, 0.64f, 0.64f, 0.92f, 0.92f, 0.88f};
  float s = sinf(c.yaw), k = cosf(c.yaw);
  auto world = [&](float x, float y, float z) -> V3 { return {c.pos.x + x * k + z * s, y, c.pos.z - x * s + z * k}; };
  float ex = cam.x - c.pos.x, ez = cam.z - c.pos.z;
  V3 eye = {ex * k - ez * s, cam.y, ex * s + ez * k};  // telecamera vista dall'auto

  // Luce al neon sotto la scocca e fari sull'asfalto
  V3 g[4] = {world(-1.35f, 0.02f, 2.5f), world(1.35f, 0.02f, 2.5f), world(1.35f, 0.02f, -2.5f), world(-1.35f, 0.02f, -2.5f)};
  poly(g, 4, red ? R1 : BL2, true);
  V3 beam[4] = {world(-0.7f, 0.02f, 2.2f), world(0.7f, 0.02f, 2.2f), world(2.9f, 0.02f, 11), world(-2.9f, 0.02f, 11)};
  poly(beam, 4, flash ? LAMP : BL3, true);
  V3 shadow[4] = {world(-0.95f, 0.03f, 2.1f), world(0.95f, 0.03f, 2.1f), world(0.95f, 0.03f, -2.1f), world(-0.95f, 0.03f, -2.1f)};
  poly(shadow, 4, SKY);

  // Fasce trasversali: muso, cofano, parabrezza, tetto, lunotto, baule, coda
  static const uint8_t BLUE[7] = {BL3, BL4, SKY, CYAN_, SKY, BL4, BL2}, RED[7] = {R2, R3, SKY, R3, SKY, R2, R1};
  for (int i = 0; i < 7; i++) {
    float ny = PZ[i] - PZ[i + 1], nz = PY[i + 1] - PY[i];
    if ((eye.y - PY[i]) * ny + (eye.z - PZ[i]) * nz <= 0) continue;
    V3 q[4] = {world(-PX[i], PY[i], PZ[i]), world(PX[i], PY[i], PZ[i]), world(PX[i + 1], PY[i + 1], PZ[i + 1]), world(-PX[i + 1], PY[i + 1], PZ[i + 1])};
    poly(q, 4, red ? RED[i] : BLUE[i]);
    if (i == 1 || i == 3 || i == 5) {  // strisce da corsa
      V3 st[4] = {world(-0.2f, PY[i] + 0.01f, PZ[i]), world(0.2f, PY[i] + 0.01f, PZ[i]), world(0.2f, PY[i + 1] + 0.01f, PZ[i + 1]), world(-0.2f, PY[i + 1] + 0.01f, PZ[i + 1])};
      poly(st, 4, WHITE_);
    }
  }
  for (int d = -1; d <= 1; d += 2) {
    if (eye.x * d < 0.9f) continue;
    V3 body[6] = {world(d * PX[0], PY[0], PZ[0]), world(d * PX[1], PY[1], PZ[1]), world(d * PX[2], PY[2], PZ[2]),
                  world(d * PX[5], PY[5], PZ[5]), world(d * PX[6], PY[6], PZ[6]), world(d * PX[7], PY[7], PZ[7])};
    poly(body, 6, red ? R2 : BL3);
    V3 cab[4] = {world(d * PX[2], PY[2], PZ[2]), world(d * PX[3], PY[3], PZ[3]), world(d * PX[4], PY[4], PZ[4]), world(d * PX[5], PY[5], PZ[5])};
    poly(cab, 4, red ? R1 : BL1);
    V3 glass[4] = {world(d * 0.90f, 0.86f, 0.68f), world(d * 0.68f, 1.13f, 0.12f), world(d * 0.68f, 1.13f, -0.88f), world(d * 0.90f, 0.90f, -1.35f)};
    poly(glass, 4, SKY);
    V3 line[4] = {world(d * 0.93f, 0.50f, 1.9f), world(d * 0.93f, 0.57f, 1.9f), world(d * 0.93f, 0.63f, -1.95f), world(d * 0.93f, 0.53f, -1.95f)};
    poly(line, 4, red ? ORANGE_ : CYAN_);
    for (int w = -1; w <= 1; w += 2)
      for (int pass = 0; pass < 2; pass++) {
        V3 o[8];
        float r = pass ? 0.21f : 0.38f;
        for (int i = 0; i < 8; i++) o[i] = world(d * (0.95f + 0.01f * pass), 0.38f + r * sinf(i * PI / 4 + 0.39f), w * 1.3f + r * cosf(i * PI / 4 + 0.39f));
        poly(o, 8, pass ? SMOKE2 : SKY);
      }
  }
  bool front = eye.z > 2.1f;
  if (front || eye.z < -2.1f)
    for (int d = -1; d <= 1; d += 2) {
      float z = front ? 2.17f : -2.12f, y0 = front ? 0.36f : 0.56f, y1 = front ? 0.52f : 0.74f;
      V3 l[4] = {world(d * 0.82f, y0, z), world(d * 0.42f, y0, z), world(d * 0.42f, y1, z), world(d * 0.82f, y1, z)};
      poly(l, 4, front ? (flash ? WHITE_ : LAMP) : (red ? ORANGE_ : R3));
    }
  // Alettone con i due supporti
  for (int d = -1; d <= 1; d += 2) {
    V3 leg[4] = {world(d * 0.62f, 0.85f, -1.75f), world(d * 0.62f, 0.85f, -2.05f), world(d * 0.62f, 1.13f, -2.12f), world(d * 0.62f, 1.10f, -1.88f)};
    poly(leg, 4, red ? R1 : BL1);
    V3 back[4] = {world(d * 0.55f, 0.85f, -2.05f), world(d * 0.69f, 0.85f, -2.05f), world(d * 0.69f, 1.13f, -2.12f), world(d * 0.55f, 1.13f, -2.12f)};
    poly(back, 4, red ? R1 : BL1);
  }
  V3 wing[4] = {world(-0.95f, 1.08f, -1.8f), world(0.95f, 1.08f, -1.8f), world(0.95f, 1.14f, -2.2f), world(-0.95f, 1.14f, -2.2f)};
  poly(wing, 4, red ? R3 : BL4);
  V3 edge[4] = {world(-0.95f, 1.14f, -2.2f), world(0.95f, 1.14f, -2.2f), world(0.95f, 1.05f, -2.2f), world(-0.95f, 1.05f, -2.2f)};
  if (eye.z < -2.2f) poly(edge, 4, red ? R1 : BL2);
}

// ---------- fumo e gomme ----------
struct Puff { V3 p; float age; };
static Puff smoke[60];
static int smokeAt;
struct Mark { V3 l, r; bool on; };
static Mark marks[48];
static int markAt;

// ---------- regia ----------
enum { CHASE, ORBIT, ROADSIDE, FRONT, SIDE, HELI, SHOTS };
static int shot = CHASE, forcedShot = -1;
static uint32_t shotAt, last, forcedAt;
static float orbit, clock_;
static V3 post;
static bool drifting;
static float fps;

static void cut(int next, uint32_t now) {
  shot = next;
  shotAt = now;
  orbit = random(628) / 100.0f;
  if (shot == ROADSIDE) {
    Node n = at(car[0].s + 34);
    post = beside(n, n.bend > 0 ? -7.5f : 7.5f, 1.1f);  // all'esterno della curva
  }
}

void raceForce(int s) {
  forcedShot = s >= 0 && s < SHOTS ? s : -1;
  forcedAt = millis();
  if (forcedShot >= 0 && track) cut(forcedShot, millis());
}
float raceFps() { return fps; }

void raceDraw(int y) {
  if (!canvas.created() || !buildTrack()) return;
  px = (uint8_t *)canvas.getPointer();
  uint32_t now = millis();
  float gapMs = now - last, dt = min(gapMs / 1000.0f, 0.08f);
  last = now;
  if (gapMs > 0 && gapMs < 500) fps += (1000 / gapMs - fps) * 0.1f;
  clock_ += dt;
  bool music = raceMusic();
  static uint32_t beats = 0;
  bool beat = music && beats != danceCount;
  beats = danceCount;
  bool flash = music && now - danceBeat < 110;

  // Guida: la velocita' segue il volume, in curva si va di traverso
  float speed = music ? 24 + 14 * danceLevel : 25;
  Node n0 = at(car[0].s);
  float bend = at(car[0].s + 5).bend;
  if (fabsf(bend) > 0.022f) drifting = true;
  else if (fabsf(bend) < 0.012f) drifting = false;
  static float v = 25;
  v += ((drifting ? speed * 0.8f : speed) - v) * min(1.0f, dt * 2);
  car[0].s = fmodf(car[0].s + v * dt, lapLen);
  car[1].s = car[0].s + 1 + 8 * sinf(clock_ * 0.42f);  // continui sorpassi
  for (int i = 0; i < 2; i++) {
    Car &c = car[i];
    float b = at(c.s + 4).bend, want = drifting ? constrain(b * 26, -0.95f, 0.95f) * (i ? 0.75f : 1) : b * 3;
    c.slide += (want - c.slide) * min(1.0f, dt * 3.5f);
    Node n = at(c.s);
    c.pos = beside(n, c.lane + 0.35f * sinf(clock_ * 1.3f + i * 2) - c.slide * 0.9f);
    c.yaw = n.yaw + c.slide;
  }
  const Car &me = car[0];

  static float smokeTime = 0;
  bool sliding = fabsf(me.slide) > 0.3f;
  smokeTime += dt;
  if (smokeTime > 0.05f) {
    smokeTime = 0;
    float s = sinf(me.yaw), k = cosf(me.yaw);
    V3 l = {me.pos.x - 0.8f * k - 1.4f * s, 0.02f, me.pos.z + 0.8f * s - 1.4f * k};
    V3 r = {me.pos.x + 0.8f * k - 1.4f * s, 0.02f, me.pos.z - 0.8f * s - 1.4f * k};
    marks[markAt] = {l, r, sliding};
    markAt = (markAt + 1) % 48;
    if (sliding) {
      for (V3 p : {l, r}) {
        p.x += random(-30, 31) / 100.0f;
        p.y = 0.3f + random(30) / 100.0f;
        p.z += random(-30, 31) / 100.0f;
        smoke[smokeAt] = {p, 0.01f + random(20) / 100.0f};
        smokeAt = (smokeAt + 1) % 60;
      }
    }
  }

  // Cambio inquadratura: a tempo se c'e' musica, e una bella ripresa appena parte la derapata
  if (now - forcedAt > 8000) forcedShot = -1;
  uint32_t age = now - shotAt;
  static bool wasDrift = false;
  if (forcedShot < 0) {
    bool passed = shot == ROADSIDE && age > 1200 && hypotf(me.pos.x - post.x, me.pos.z - post.z) > 26 && age > 2200;
    if (drifting && !wasDrift && age > 2000) cut(random(2) ? ORBIT : random(2) ? FRONT : SIDE, now);
    else if (passed || (age > 4500 && (beat || !music)) || age > 7000) cut((shot + 1 + random(SHOTS - 1)) % SHOTS, now);
  } else if (shot == ROADSIDE && age > 3000) cut(ROADSIDE, now);
  wasDrift = drifting;

  float t = age / 1000.0f, h = n0.yaw;
  V3 target = {me.pos.x, 0.7f, me.pos.z}, from;
  auto around = [&](float a, float d, float up) -> V3 { return {me.pos.x + sinf(a) * d, up, me.pos.z + cosf(a) * d}; };
  switch (shot) {
    case ORBIT: from = around(h + orbit + t * 1.15f, 6.2f, 1.5f + 0.9f * sinf(t)); break;
    case ROADSIDE: from = post; break;
    case FRONT: from = around(h + 0.35f * sinf(t * 0.8f), 6.5f, 0.75f); break;
    case SIDE: from = around(h - PI / 2 + 0.5f - t * 0.2f, 5.6f, 0.9f); break;
    case HELI: from = around(h + PI + 0.5f * sinf(t * 0.5f), 11, 9); break;
    default: from = around(h + PI + 0.15f * sinf(t), 6.8f, 2.1f); target = around(h, 2.5f, 0.8f);
  }
  float wantFocal = shot == ROADSIDE ? 150 + 7 * hypotf(me.pos.x - post.x, me.pos.z - post.z) : 185;
  focal = min(wantFocal, 380.0f) * (flash ? 1.03f : 1);
  lookAt(from, target);

  // Cielo, stelle, citta' e terreno
  uint16_t pal[16];
  for (int i = 0; i < 16; i++) pal[i] = tft.color565(RGB[i][0], RGB[i][1], RGB[i][2]);
  canvas.createPalette(pal);
  int horizon = constrain((int)(H / 2 - focal * tanf(camPitch)), 0, H);
  memset(px, SKY * 17, W / 2 * horizon);
  memset(px + W / 2 * horizon, GROUND * 17, W / 2 * (H - horizon));
  if (horizon > 0) {
    for (int i = 0; i < 40; i++) {
      float a = wrapPi(i * 2.399f - camYaw);
      if (fabsf(a) < 0.95f) dot(W / 2 + focal * tanf(a), horizon - 30 - i * 53 % 90, i % 3 ? BL3 : WHITE_);
    }
    float m = wrapPi(1.0f - camYaw);
    if (fabsf(m) < 1.1f) canvas.fillCircle(W / 2 + focal * tanf(m), horizon - 46, 9, WHITE_);
    for (int i = 0; i < 72; i++) {
      float a = wrapPi(i * TWO_PI / 72 - camYaw);
      if (fabsf(a) > 1.05f) continue;
      int x = W / 2 + focal * tanf(a), w = focal * 0.075f / (cosf(a) * cosf(a)), tall = 7 + i * i * 7 % 23;
      for (int yy = 0; yy < tall; yy++) span(x, x + w, horizon - 1 - yy, i & 1 ? GROUND : ASPHALT, false);
      for (int k = 0; k < 4; k++)
        if (i * 5 + k * 3 & 2) dot(x + 2 + k * 5 % max(w - 2, 1), horizon - 3 - (k * 7 + i) % tall, k & 1 ? LAMP : BL4);
    }
  }

  // Pista: asfalto, cordoli, tratteggio
  for (int layer = 0; layer < 2; layer++)
    for (int i = 0; i < N; i++) {
      const Node &a = track[i], &b = track[(i + 1) % N];
      float dx = a.x - cam.x, dz = a.z - cam.z;
      if (dx * dx + dz * dz > 75 * 75 || dx * sy + dz * cy_ < -9) continue;
      if (!layer) {
        V3 q[4] = {beside(a, -ROAD), beside(a, ROAD), beside(b, ROAD), beside(b, -ROAD)};
        poly(q, 4, ASPHALT);
      } else {
        for (int d = -1; d <= 1; d += 2) {
          V3 q[4] = {beside(a, d * ROAD), beside(a, d * (ROAD + 0.7f)), beside(b, d * (ROAD + 0.7f)), beside(b, d * ROAD)};
          poly(q, 4, i & 1 ? CYAN_ : BL2);
        }
        if (i & 1) {
          V3 q[4] = {beside(a, -0.12f), beside(a, 0.12f), beside(b, 0.12f), beside(b, -0.12f)};
          poly(q, 4, SMOKE2);
        }
      }
    }
  for (int i = 0; i < 47; i++) {
    const Mark &a = marks[(markAt + i) % 48], &b = marks[(markAt + i + 1) % 48];
    if (!a.on || !b.on) continue;
    for (int w = 0; w < 2; w++) {
      V3 p = w ? a.r : a.l, q = w ? b.r : b.l;
      float dx = q.x - p.x, dz = q.z - p.z, len = max(hypotf(dx, dz), 0.01f), ox = dz / len * 0.13f, oz = -dx / len * 0.13f;
      V3 m[4] = {{p.x - ox, 0.02f, p.z - oz}, {p.x + ox, 0.02f, p.z + oz}, {q.x + ox, 0.02f, q.z + oz}, {q.x - ox, 0.02f, q.z - oz}};
      poly(m, 4, SKY);
    }
  }

  // Lampioni e auto, dal piu' lontano al piu' vicino
  float zMe = toCam(me.pos).z;
  auto lamps = [&](bool behind) {
    for (int i = 0; i < N; i += 7) {
      int d = i / 7 & 1 ? 1 : -1;
      V3 foot = beside(track[i], d * 8.5f), top = foot, arm = beside(track[i], d * 6.2f, 5.2f);
      top.y = 5.2f;
      float x0, y0, x1, y1, x2, y2, z;
      if (!project(foot, x0, y0, z) || !project(top, x1, y1, z) || !project(arm, x2, y2, z)) continue;
      if (z > 70 || (z > zMe) != behind || fabsf(x0) > 900 || fabsf(x1) > 900 || fabsf(x2) > 900) continue;
      int w = max(1, (int)(focal * 0.09f / z));
      for (int k = 0; k < w; k++) canvas.drawLine(x0 + k, y0, x1 + k, y1, SMOKE1);
      canvas.drawLine(x1, y1, x2, y2, SMOKE1);
      canvas.fillCircle(x2, y2, constrain((int)(focal * 0.22f / z), 1, 9), LAMP);
    }
  };
  lamps(true);
  bool redFirst = toCam(car[1].pos).z > zMe;
  for (int i = 0; i < 2; i++) {
    bool red = redFirst == (i == 0);
    if (toCam(car[red].pos).z > -3) drawCar(car[red], red, flash);
  }
  for (auto &p : smoke) {
    if (p.age <= 0) continue;
    p.age += dt;
    p.p.y += dt * 0.9f;
    if (p.age > 1.5f) { p.age = 0; continue; }
    float x, yy, z;
    if (!project(p.p, x, yy, z) || z < 1.2f || fabsf(x) > 600) continue;
    puff(x, yy, min(46, (int)(focal * (0.25f + 0.85f * p.age) / z)), p.age < 0.7f ? SMOKE2 : SMOKE1);
  }
  lamps(false);

  // Equalizzatore: decorativo, mosso dal volume generale
  if (music) {
    static float bar[12];
    for (int i = 0; i < 12; i++) {
      float want = danceLevel * (0.45f + 0.55f * fabsf(sinf(clock_ * (3 + i * 0.7f) + i * 1.9f)));
      bar[i] += (want - bar[i]) * min(1.0f, dt * (want > bar[i] ? 22 : 7));
      for (int k = 0; k < 8 && k < bar[i] * 9; k++)
        for (int q = 0; q < 2; q++) span(238 + i * 6, 242 + i * 6, HUD_Y - k * 3 - q, k > 6 ? R3 : k > 4 ? WHITE_ : CYAN_, false);
    }
  }
  canvas.setTextFont(1);
  canvas.setTextSize(1);
  canvas.setTextColor(CYAN_);
  canvas.setCursor(6, 6);
  canvas.printf("%3d km/h", (int)(v * 6.2f));
  if (sliding) {
    canvas.setTextColor((now / 150) % 2 ? ORANGE_ : WHITE_);
    canvas.setCursor(6, 18);
    canvas.print("DRIFT!");
  }
  canvas.pushSprite(0, y);
}
