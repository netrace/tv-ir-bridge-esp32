#include "display.h"

#include <GxEPD2_BW.h>
#include <HomeSpan.h>
#include <SPI.h>
#include <qrcode.h>

#include "board.h"
#include "screens.h"
#include "state.h"

static GxEPD2_BW<GxEPD2_154_D67, GxEPD2_154_D67::HEIGHT> epd(
    GxEPD2_154_D67(EPD_CS_PIN, EPD_DC_PIN, EPD_RST_PIN, EPD_BUSY_PIN));

static const int FULL_REFRESH_EVERY = 30;  // partial refreshes between full ones

static TaskHandle_t displayTask = nullptr;
static DisplaySetupInfo setupInfo;
static volatile bool forceFull = true;

// ---------------------------------------------------------------------------
// QR code, drawn with the ESP-IDF qrcode component

static Adafruit_GFX *qrGfx;
static int qrTop, qrMaxPx, qrHeight;

static void qrDraw(esp_qrcode_handle_t qr) {
  int size = esp_qrcode_get_size(qr);
  int scale = qrMaxPx / size;
  if (scale < 1) scale = 1;
  int left = (qrGfx->width() - size * scale) / 2;
  for (int y = 0; y < size; y++) {
    for (int x = 0; x < size; x++) {
      if (esp_qrcode_get_module(qr, x, y)) {
        qrGfx->fillRect(left + x * scale, qrTop + y * scale, scale, scale, GxEPD_BLACK);
      }
    }
  }
  qrHeight = size * scale;
}

int drawQrCode(Adafruit_GFX &g, const char *payload, int y, int maxPx) {
  qrGfx = &g;
  qrTop = y;
  qrMaxPx = maxPx;
  qrHeight = 0;
  esp_qrcode_config_t cfg = ESP_QRCODE_CONFIG_DEFAULT();
  cfg.display_func = qrDraw;
  cfg.qrcode_ecc_level = ESP_QRCODE_ECC_MED;
  esp_qrcode_generate(&cfg, payload);
  return qrHeight;
}

// ---------------------------------------------------------------------------

static Screen screenFor(const BridgeState &s) {
  switch (s.homespanStatus) {
    case HS_AP_STARTED:
    case HS_AP_CONNECTED:
    case HS_WIFI_NEEDED:
      return SCREEN_AP;
    case HS_WIFI_CONNECTING:
    case HS_WIFI_SCANNING:
      return SCREEN_WIFI;
    case HS_PAIRING_NEEDED:
      return SCREEN_PAIR;
    case HS_PAIRED:
    case HS_CONNECTED:
      return SCREEN_MAIN;
    default:
      return SCREEN_BOOT;
  }
}

static bool sameContent(Screen screen, const BridgeState &a, const BridgeState &b) {
  switch (screen) {
    case SCREEN_PAIR:
      return strcmp(a.ip, b.ip) == 0;
    case SCREEN_MAIN:
      return a.ampOn == b.ampOn && a.muted == b.muted && a.tvConnected == b.tvConnected &&
             a.tvConfigured == b.tvConfigured && a.tvPairingPrompt == b.tvPairingPrompt &&
             a.tvVolume == b.tvVolume && a.wifiConnected == b.wifiConnected &&
             strcmp(a.ip, b.ip) == 0 && strcmp(a.hostname, b.hostname) == 0;
    default:
      return true;
  }
}

static void displayLoop(void *) {
  Screen lastScreen = SCREEN_NONE;
  BridgeState last;
  int partials = 0;

  for (;;) {
    ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(60000));
    vTaskDelay(pdMS_TO_TICKS(150));  // let bursts (volume steps) settle
    ulTaskNotifyTake(pdTRUE, 0);

    BridgeState s = stateGet();
    Screen screen = screenFor(s);
    bool full = forceFull || screen != lastScreen || partials >= FULL_REFRESH_EVERY;
    if (!full && sameContent(screen, s, last)) continue;
    forceFull = false;

    if (full) {
      epd.setFullWindow();
    } else {
      epd.setPartialWindow(0, 0, epd.width(), epd.height());
    }
    drawScreen(epd, screen, s, setupInfo);
    epd.display(!full);
    epd.powerOff();

    partials = full ? 0 : partials + 1;
    lastScreen = screen;
    last = s;
  }
}

// ---------------------------------------------------------------------------

void displayBegin(const DisplaySetupInfo &info) {
  setupInfo = info;

  pinMode(EPD_PWR_PIN, OUTPUT);
  digitalWrite(EPD_PWR_PIN, LOW);  // power the panel
  delay(20);

  // Configure the control pins before GxEPD2 writes them (it writes before
  // pinMode, which Arduino core 3 reports as an error). CS stays a GPIO
  // driven by GxEPD2, so it is not handed to the SPI peripheral.
  for (int pin : {EPD_CS_PIN, EPD_DC_PIN, EPD_RST_PIN}) {
    pinMode(pin, OUTPUT);
    digitalWrite(pin, HIGH);
  }
  SPI.begin(EPD_SCK_PIN, -1, EPD_MOSI_PIN, -1);
  epd.epd2.selectSPI(SPI, SPISettings(10000000, MSBFIRST, SPI_MODE0));
  epd.init(0, true, 10, false);
  epd.setRotation(EPD_ROTATION);

  xTaskCreatePinnedToCore(displayLoop, "display", 12288, nullptr, 1, &displayTask, 0);
  displayRequestUpdate();
}

void displayRequestUpdate() {
  if (displayTask) xTaskNotifyGive(displayTask);
}

void displayForceFull() {
  forceFull = true;
  displayRequestUpdate();
}
