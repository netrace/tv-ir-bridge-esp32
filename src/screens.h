#pragma once

// Screen layouts for the 200x200 e-Paper. Pure Adafruit GFX drawing, with no
// hardware access, so the same code also renders the previews in tools/.

#include <Adafruit_GFX.h>

#include "display.h"
#include "state.h"

enum Screen { SCREEN_NONE, SCREEN_BOOT, SCREEN_AP, SCREEN_WIFI, SCREEN_PAIR, SCREEN_MAIN };

void drawScreen(Adafruit_GFX &g, Screen screen, const BridgeState &s, const DisplaySetupInfo &info);

// Provided by the platform: draws the QR code of payload, horizontally
// centered, top edge at y, at most maxPx wide. Returns the height drawn.
int drawQrCode(Adafruit_GFX &g, const char *payload, int y, int maxPx);
