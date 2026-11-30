// Renders the e-Paper screens to PBM images, using the firmware's own
// layout code (src/screens.cpp) on top of Adafruit GFX. See render.sh.
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <vector>

#include "HapQR.h"
#include "screens.h"

static std::vector<std::string> qrRows;

int drawQrCode(Adafruit_GFX &g, const char *, int y, int maxPx) {
  int size = (int)qrRows.size();
  if (!size) return 0;
  int scale = maxPx / size;
  int left = (g.width() - size * scale) / 2;
  for (int r = 0; r < size; r++)
    for (int c = 0; c < size; c++)
      if (qrRows[r][c] == '1') g.fillRect(left + c * scale, y + r * scale, scale, scale, 0);
  return size * scale;
}

static void save(GFXcanvas1 &c, const std::string &path) {
  FILE *f = fopen(path.c_str(), "wb");
  fprintf(f, "P4\n%d %d\n", c.width(), c.height());
  // GFXcanvas1: 1 = set (white here), PBM: 1 = black, so invert.
  int bytes = (c.width() + 7) / 8 * c.height();
  const uint8_t *buf = c.getBuffer();
  for (int i = 0; i < bytes; i++) fputc(~buf[i] & 0xFF, f);
  fclose(f);
}

static const char *CODE = "48273615";

int main(int argc, char **argv) {
  HapQR qr;
  std::string payload = qr.get(strtoul(CODE, nullptr, 10), "TVIR", 31);  // 31 = Television
  if (argc > 1 && std::string(argv[1]) == "payload") {
    printf("%s\n", payload.c_str());
    return 0;
  }
  if (argc < 3) {
    fprintf(stderr, "usage: preview payload | preview <qr.txt> <outdir>\n");
    return 1;
  }
  std::ifstream in(argv[1]);
  for (std::string line; std::getline(in, line);) if (!line.empty()) qrRows.push_back(line);
  std::string out = argv[2];

  DisplaySetupInfo info;
  info.qrPayload = payload.c_str();
  info.setupCode = CODE;
  info.apSsid = "TV-IR-Bridge";
  info.apPassword = "k7mq3xha";  // random on the device

  BridgeState base;
  base.tvConfigured = true;
  base.homekitPaired = true;
  base.wifiConnected = true;
  strcpy(base.ip, "192.168.1.57");
  strcpy(base.hostname, "tv-ir-bridge.local");

  struct Case {
    const char *name;
    Screen screen;
    BridgeState s;
  };
  std::vector<Case> cases;
  auto add = [&](const char *name, Screen screen, BridgeState s) { cases.push_back({name, screen, s}); };

  add("01_avvio", SCREEN_BOOT, base);
  add("02_wifi_setup", SCREEN_AP, base);
  add("03_wifi_connessione", SCREEN_WIFI, base);
  { BridgeState s = base; s.homekitPaired = false; add("04_abbinamento_casa", SCREEN_PAIR, s); }
  { BridgeState s = base; s.tvConfigured = false; add("05_tv_da_configurare", SCREEN_MAIN, s); }
  { BridgeState s = base; add("06_spento", SCREEN_MAIN, s); }
  { BridgeState s = base; s.tvPairingPrompt = true; add("07_autorizza_tv", SCREEN_MAIN, s); }
  { BridgeState s = base; s.ampOn = true; s.tvConnected = true; s.tvVolume = 23; add("08_volume", SCREEN_MAIN, s); }
  { BridgeState s = base; s.ampOn = true; s.tvConnected = true; s.tvVolume = 100; add("09_volume_max", SCREEN_MAIN, s); }
  { BridgeState s = base; s.ampOn = true; s.tvConnected = true; s.muted = true; s.tvVolume = 23; add("10_muto", SCREEN_MAIN, s); }
  { BridgeState s = base; s.ampOn = true; add("11_acceso_da_casa", SCREEN_MAIN, s); }
  { BridgeState s = base; s.wifiConnected = false; add("12_wifi_perso", SCREEN_MAIN, s); }

  for (auto &c : cases) {
    GFXcanvas1 canvas(200, 200);
    drawScreen(canvas, c.screen, c.s, info);
    save(canvas, out + "/" + c.name + ".pbm");
  }
  printf("%zu screens\n", cases.size());
  return 0;
}
