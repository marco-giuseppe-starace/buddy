#pragma once
#include <Arduino.h>
#include <map>
// Impostazioni in un file di testo per gruppo, scritto in modo atomico.
class Preferences {
  std::string file; std::map<std::string, std::string> m;
  void save();
 public:
  void begin(const char *name);
  int getInt(const char *k, int d = 0) { auto i = m.find(k); return i == m.end() ? d : atoi(i->second.c_str()); }
  unsigned getUInt(const char *k, unsigned d = 0) { return getInt(k, d); }
  uint8_t getUChar(const char *k, uint8_t d = 0) { return getInt(k, d); }
  String getString(const char *k, const char *d) { auto i = m.find(k); return i == m.end() ? String(d) : String(i->second); }
  void putInt(const char *k, int v) { m[k] = std::to_string(v); save(); }
  void putUInt(const char *k, unsigned v) { putInt(k, v); }
  void putUChar(const char *k, uint8_t v) { putInt(k, v); }
  void putString(const char *k, const String &v) { m[k] = v; save(); }
};
