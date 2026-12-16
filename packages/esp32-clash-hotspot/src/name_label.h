#pragma once

#include <stdint.h>

class TFT_eSPI;
void drawNameLabel(TFT_eSPI& lcd, const char* name, int center, int y, int width, uint16_t color);
