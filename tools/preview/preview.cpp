// Renders the e-Paper screens to PBM images, using the firmware's own
// layout code (src/screens.cpp) on top of Adafruit GFX. See render.sh.
//
//   preview payloads           print the QR code payloads, one per line
//   preview <qrdir> <outdir>   render the screens; <qrdir>/qr_<n>.txt holds the
//                              module matrix of payload n (rows of 0 and 1)
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <map>
#include <vector>

#include "HapQR.h"
#include "screens.h"

static const char *CODE = "48273615";
static const char *AP_SSID = "TV-IR-Bridge";
static const char *AP_PASSWORD = "k7mq3xha";  // random on the device

static std::vector<std::string> payloads;
static std::map<std::string, std::vector<std::string>> matrices;

int drawQrCode(Adafruit_GFX &g, const char *payload, int y, int maxPx) {
  auto it = matrices.find(payload);
  if (it == matrices.end()) {
    fprintf(stderr, "no QR matrix for payload: %s\n", payload);
    return 0;
  }
  const std::vector<std::string> &rows = it->second;
  int size = (int)rows.size();
  int scale = maxPx / size;
  int left = (g.width() - size * scale) / 2;
  for (int r = 0; r < size; r++)
    for (int c = 0; c < size; c++)
      if (rows[r][c] == '1') g.fillRect(left + c * scale, y + r * scale, scale, scale, 0);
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

int main(int argc, char **argv) {
  HapQR qr;
  std::string homekit = qr.get(strtoul(CODE, nullptr, 10), "TVIR", 31);  // 31 = Television
  payloads.push_back(homekit);
  // Must match drawAp() in src/screens.cpp (no characters to escape here).
  payloads.push_back(std::string("WIFI:T:WPA;S:") + AP_SSID + ";P:" + AP_PASSWORD + ";;");

  if (argc > 1 && std::string(argv[1]) == "payloads") {
    for (auto &p : payloads) printf("%s\n", p.c_str());
    return 0;
  }
  if (argc < 3) {
    fprintf(stderr, "usage: preview payloads | preview <qrdir> <outdir>\n");
    return 1;
  }
  for (size_t i = 0; i < payloads.size(); i++) {
    std::ifstream in(std::string(argv[1]) + "/qr_" + std::to_string(i) + ".txt");
    std::vector<std::string> rows;
    for (std::string line; std::getline(in, line);) if (!line.empty()) rows.push_back(line);
    matrices[payloads[i]] = rows;
  }
  std::string out = argv[2];

  DisplaySetupInfo info;
  info.qrPayload = homekit.c_str();
  info.setupCode = CODE;
  info.apSsid = AP_SSID;
  info.apPassword = AP_PASSWORD;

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

  add("01_boot", SCREEN_BOOT, base);
  add("02_wifi_setup", SCREEN_AP, base);
  add("03_wifi_connecting", SCREEN_WIFI, base);
  { BridgeState s = base; s.homekitPaired = false; add("04_homekit_pairing", SCREEN_PAIR, s); }
  { BridgeState s = base; s.tvConfigured = false; add("05_tv_not_configured", SCREEN_MAIN, s); }
  { BridgeState s = base; add("06_off", SCREEN_MAIN, s); }
  { BridgeState s = base; s.tvPairingPrompt = true; add("07_tv_pairing", SCREEN_MAIN, s); }
  { BridgeState s = base; s.ampOn = true; s.tvConnected = true; s.tvVolume = 23; add("08_volume", SCREEN_MAIN, s); }
  { BridgeState s = base; s.ampOn = true; s.tvConnected = true; s.tvVolume = 100; add("09_volume_max", SCREEN_MAIN, s); }
  { BridgeState s = base; s.ampOn = true; s.tvConnected = true; s.muted = true; s.tvVolume = 23; add("10_muted", SCREEN_MAIN, s); }
  { BridgeState s = base; s.ampOn = true; add("11_on_from_homekit", SCREEN_MAIN, s); }
  { BridgeState s = base; s.wifiConnected = false; add("12_wifi_lost", SCREEN_MAIN, s); }

  for (auto &c : cases) {
    GFXcanvas1 canvas(200, 200);
    drawScreen(canvas, c.screen, c.s, info);
    save(canvas, out + "/" + c.name + ".pbm");
  }
  printf("%zu screens\n", cases.size());
  return 0;
}
