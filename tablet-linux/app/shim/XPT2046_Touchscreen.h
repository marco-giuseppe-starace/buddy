#pragma once
#include <SPI.h>
struct TS_Point { int x, y, z; };
struct XPT2046_Touchscreen { XPT2046_Touchscreen(int, int) {} void begin(SPIClass &) {} void setRotation(int) {} bool touched(); TS_Point getPoint(); };
