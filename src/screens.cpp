#include "screens.h"

#include <Fonts/FreeSans9pt7b.h>
#include <Fonts/FreeSansBold12pt7b.h>
#include <Fonts/FreeSansBold18pt7b.h>
#include <Fonts/FreeSansBold24pt7b.h>

static const uint16_t BLACK = 0x0000;
static const uint16_t WHITE = 0xFFFF;

static Adafruit_GFX *gfx = nullptr;

static int width() { return gfx->width(); }

static void textCentered(const char *text, int y, const GFXfont *font) {
  int16_t x1, y1;
  uint16_t w, h;
  gfx->setFont(font);
  gfx->getTextBounds(text, 0, 0, &x1, &y1, &w, &h);
  gfx->setCursor((width() - (int)w) / 2 - x1, y);
  gfx->print(text);
}

static void textAt(const char *text, int x, int y, const GFXfont *font) {
  gfx->setFont(font);
  gfx->setCursor(x, y);
  gfx->print(text);
}

static String formatCode(const String &c) {
  if (c.length() != 8) return c;
  return c.substring(0, 3) + "-" + c.substring(3, 5) + "-" + c.substring(5);
}

// ---------------------------------------------------------------------------

static void drawBoot() {
  textCentered("TV IR Bridge", 92, &FreeSansBold12pt7b);
  textCentered("Avvio...", 126, &FreeSans9pt7b);
}

static void drawAp(const DisplaySetupInfo &info) {
  textCentered("Configura WiFi", 24, &FreeSansBold12pt7b);
  gfx->drawFastHLine(0, 34, width(), BLACK);
  textAt("Collegati alla rete", 6, 58, &FreeSans9pt7b);
  textCentered(info.apSsid.c_str(), 84, &FreeSansBold12pt7b);
  textAt("Password", 6, 110, &FreeSans9pt7b);
  textCentered(info.apPassword.c_str(), 136, &FreeSansBold12pt7b);
  gfx->drawFastHLine(0, 150, width(), BLACK);
  textCentered("Pagina di setup:", 172, &FreeSans9pt7b);
  textCentered("192.168.4.1", 193, &FreeSans9pt7b);
}

static void drawWifi() {
  textCentered("WiFi", 76, &FreeSansBold12pt7b);
  textCentered("Connessione...", 108, &FreeSans9pt7b);
  gfx->drawFastHLine(0, 150, width(), BLACK);
  textCentered("BOOT premuto 10 s", 172, &FreeSans9pt7b);
  textCentered("per cambiare rete", 192, &FreeSans9pt7b);
}

static void drawPair(const BridgeState &s, const DisplaySetupInfo &info) {
  textCentered("Aggiungi a Casa", 22, &FreeSans9pt7b);
  drawQrCode(*gfx, info.qrPayload.c_str(), 38, 110);
  textCentered(formatCode(info.setupCode).c_str(), 172, &FreeSansBold12pt7b);
  textCentered(s.ip, 196, &FreeSans9pt7b);
}

static void drawMain(const BridgeState &s) {
  // Header: TV link
  const char *tv = !s.tvConfigured   ? "TV da configurare"
                   : s.tvConnected     ? "TV accesa"
                   : s.tvPairingPrompt ? "Autorizza sulla TV"
                                       : "TV spenta";
  textCentered(tv, 17, &FreeSans9pt7b);
  gfx->drawFastHLine(0, 26, width(), BLACK);

  // Body: amplifier
  if (!s.ampOn) {
    textCentered("SPENTO", 112, &FreeSansBold18pt7b);
  } else if (s.muted) {
    gfx->fillRoundRect(30, 70, width() - 60, 56, 8, BLACK);
    gfx->setTextColor(WHITE);
    textCentered("MUTO", 111, &FreeSansBold18pt7b);
    gfx->setTextColor(BLACK);
  } else if (s.tvVolume >= 0) {
    char vol[8];
    snprintf(vol, sizeof(vol), "%d", s.tvVolume);
    textCentered("volume TV", 52, &FreeSans9pt7b);
    textCentered(vol, 104, &FreeSansBold24pt7b);
    int barW = width() - 40;
    gfx->drawRect(20, 122, barW, 16, BLACK);
    int level = s.tvVolume < 0 ? 0 : s.tvVolume > 100 ? 100 : s.tvVolume;
    gfx->fillRect(22, 124, (barW - 4) * level / 100, 12, BLACK);
  } else {
    textCentered("ACCESO", 112, &FreeSansBold18pt7b);
  }

  // Footer: how to reach the web interface
  gfx->drawFastHLine(0, 172, width(), BLACK);
  if (!s.wifiConnected) {
    textCentered("WiFi non connesso", 193, &FreeSans9pt7b);
  } else if (!s.tvConfigured) {
    char line[32];
    snprintf(line, sizeof(line), "Apri %s", s.ip);
    textCentered(line, 193, &FreeSans9pt7b);
  } else {
    textCentered(s.hostname[0] ? s.hostname : s.ip, 193, &FreeSans9pt7b);
  }
}

void drawScreen(Adafruit_GFX &g, Screen screen, const BridgeState &s, const DisplaySetupInfo &info) {
  gfx = &g;
  g.fillScreen(WHITE);
  g.setTextColor(BLACK);
  g.setTextWrap(false);
  switch (screen) {
    case SCREEN_AP: drawAp(info); break;
    case SCREEN_WIFI: drawWifi(); break;
    case SCREEN_PAIR: drawPair(s, info); break;
    case SCREEN_MAIN: drawMain(s); break;
    default: drawBoot(); break;
  }
}
