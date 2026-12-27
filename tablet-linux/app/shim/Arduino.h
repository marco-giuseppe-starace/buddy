// Strato minimo "Arduino" per Linux: basta al programma della schedina ESP32.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cstdarg>
#include <string>
using std::max; using std::min;
#define PI 3.1415926535897932384626433832795f
#define TWO_PI 6.283185307179586476925286766559f
#define DEG_TO_RAD 0.017453292519943295f
#define HIGH 1
#define LOW 0
#define INPUT_PULLUP 5
#define VSPI 3
#ifndef constrain
#define constrain(a, lo, hi) ((a) < (lo) ? (lo) : ((a) > (hi) ? (hi) : (a)))
#endif
class String : public std::string {
 public:
  String() {}
  String(const char *s) : std::string(s ? s : "") {}
  String(const std::string &s) : std::string(s) {}
  explicit String(char c) : std::string(1, c) {}
  explicit String(int v) : std::string(std::to_string(v)) {}
  explicit String(unsigned v) : std::string(std::to_string(v)) {}
  explicit String(long v) : std::string(std::to_string(v)) {}
  explicit String(unsigned long v) : std::string(std::to_string(v)) {}
  String(double v, int d) { char b[48]; snprintf(b, sizeof b, "%.*f", d, v); assign(b); }
  unsigned length() const { return size(); }
  String substring(unsigned a, unsigned b) const { return a >= size() ? String() : String(substr(a, b - a)); }
  bool concat(const char *s) { append(s); return true; }
  bool concat(const char *s, unsigned n) { append(s, n); return true; }
  String &operator+=(const char *s) { append(s); return *this; }
  String &operator+=(char c) { push_back(c); return *this; }
  String &operator+=(const String &s) { append(s); return *this; }
};
inline String operator+(const String &a, const String &b) { String r(a); r.append(b); return r; }
inline String operator+(const String &a, const char *b) { String r(a); r.append(b); return r; }
inline String operator+(const char *a, const String &b) { String r(a); r.append(b); return r; }
uint32_t millis();
void delay(uint32_t ms);
long random(long hi);
long random(long lo, long hi);
long map(long x, long a, long b, long c, long d);
inline void pinMode(int, int) {}
int digitalRead(int);
inline void ledcSetup(int, int, int) {}
inline void ledcAttachPin(int, int) {}
void ledcWrite(int ch, int duty);
struct SerialPort {
  void begin(int); void setRxBufferSize(int) {}
  int available(); int read();
  size_t write(uint8_t c) { return write(&c, 1); }
  size_t write(const uint8_t *p, size_t n);
  void print(const String &s) { write((const uint8_t *)s.data(), s.size()); }
  void println(const char *s) { print(String(s) + "\r\n"); }
  void printf(const char *f, ...) __attribute__((format(printf, 2, 3)));
};
extern SerialPort Serial;
struct EspClass { unsigned getFreeHeap(); };
extern EspClass ESP;
