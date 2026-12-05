#include <Arduino.h>
#include <ESPmDNS.h>
#include <HomeSpan.h>
#include <WiFi.h>
#include <esp_random.h>
#include <esp_heap_caps.h>
#include <esp_system.h>
#include <mbedtls/platform.h>
#include <mdns.h>
#include <nvs.h>

#include "amp.h"
#include "board.h"
#include "console_log.h"
#include "display.h"
#include "matter_bridge.h"
#include "mqtt.h"
#include "settings.h"
#include "setup_portal.h"
#include "state.h"
#include "tv_discovery.h"
#include "tv_source.h"
#include "updater.h"
#include "version.h"
#include "web.h"

static const char AP_SSID[] = "TV-IR-Bridge";
static char apPassword[9];  // random on every boot, shown on the display
static const uint16_t HOMEKIT_PORT = 1201;  // port 80 is for the web interface

// HomeKit characteristics, kept to reflect changes coming from elsewhere.
static SpanCharacteristic *hkActive = nullptr;
static SpanCharacteristic *hkMute = nullptr;

void homekitReflectPower(bool on) {
  if (hkActive && hkActive->getVal() != (on ? 1 : 0)) hkActive->setVal(on ? 1 : 0);
}

void homekitReflectMute(bool muted) {
  if (hkMute && hkMute->getVal<bool>() != muted) hkMute->setVal(muted);
}

// ---------------------------------------------------------------------------
// HomeKit: the amplifier is a Television accessory with a linked speaker.
// Power from the Home app, volume and mute from the Remote in Control Center.

struct AmpTelevision : Service::Television {
  SpanCharacteristic *active = new Characteristic::Active(0);
  SpanCharacteristic *activeId = new Characteristic::ActiveIdentifier(1);
  SpanCharacteristic *remoteKey = new Characteristic::RemoteKey();

  AmpTelevision() : Service::Television() {
    new Characteristic::ConfiguredName(settings.homekitName.c_str());
    hkActive = active;
  }

  boolean update() override {
    if (active->updated()) ampPower(active->getNewVal(), FROM_HOMEKIT);
    return true;
  }
};

struct AmpSpeaker : Service::TelevisionSpeaker {
  SpanCharacteristic *mute = new Characteristic::Mute(0);
  SpanCharacteristic *volumeType =
      new Characteristic::VolumeControlType(Characteristic::VolumeControlType::RELATIVE);
  SpanCharacteristic *selector = new Characteristic::VolumeSelector();

  AmpSpeaker() : Service::TelevisionSpeaker() { hkMute = mute; }

  boolean update() override {
    if (mute->updated()) ampMute(mute->getNewVal(), FROM_HOMEKIT);
    if (selector->updated()) {
      ampVolume(selector->getNewVal() == Characteristic::VolumeSelector::VOLUME_UP, FROM_HOMEKIT);
    }
    return true;
  }
};

// ---------------------------------------------------------------------------
// TV events

static void onTvConnected() {
  logEvent("TV on");
  stateSetTv(true);
  ampTvChanged(true);  // amplifier on
}

static void onTvDisconnected() {
  logEvent("TV off or unreachable");
  stateSetTv(false);
  ampTvChanged(false);  // amplifier off a few seconds later
}

static void onTvPrompt() { stateSetTvPrompt(true); }
static void onTvMute(bool muted) { ampMute(muted, FROM_TV); }
static void onTvVolumeLevel(int level) { stateSetTvVolume(level); }
static void onTvVolumeStep(bool up) { ampVolume(up, FROM_TV); }

// ---------------------------------------------------------------------------
// HomeSpan callbacks

static bool portalPending = false;  // no WiFi configured: open our setup portal from loop()

static void onHomeSpanStatus(HS_STATUS status) {
  stateSetHomeSpan(status);
  if (status == HS_WIFI_NEEDED) portalPending = true;
  if (status == HS_PAIRED || status == HS_CONNECTED) stateSetPaired(true);
  if (status == HS_PAIRING_NEEDED) stateSetPaired(false);
  Serial.printf("[HomeSpan] %s\n", homeSpan.statusString(status));
}

static void onPaired(boolean paired) {
  logEvent(paired ? "Paired with HomeKit" : "Unpaired from HomeKit");
  stateSetPaired(paired);
}

static void onNetworkUp(int count) {
  // The board is always powered from USB: WiFi modem sleep only adds about
  // 100 ms of latency and drops multicast (Bonjour), which breaks HomeKit
  // pairing on weaker links. Applied on every (re)connection.
  WiFi.setSleep(false);

  String ip = WiFi.localIP().toString();
  String host = DEVICE_HOSTNAME ".local";
  stateSetNetwork(true, ip.c_str(), host.c_str());
  logEvent("WiFi connected, IP %s, RSSI %d dBm", ip.c_str(), WiFi.RSSI());

  // HomeSpan starts mDNS inside the "got IP" event, so mDNS can miss that
  // event: then it answers direct (unicast) questions but never joins the
  // multicast group, and Apple Home cannot find the accessory. Enable the
  // interface and announce the services explicitly (harmless when already on).
  esp_err_t err = mdns_netif_action(WiFi.STA.netif(), (mdns_event_actions_t)(MDNS_EVENT_ENABLE_IP4 | MDNS_EVENT_ANNOUNCE_IP4));
  if (err != ESP_OK) logEvent("mDNS: enable failed (%s)", esp_err_to_name(err));
  if (count != 1) return;  // services below survive reconnections

  webBegin();
  MDNS.addService("http", "tcp", 80);
  mqttBegin();

  TvEvents ev;
  ev.connected = onTvConnected;
  ev.disconnected = onTvDisconnected;
  ev.prompt = onTvPrompt;
  ev.muteChanged = onTvMute;
  ev.volumeLevel = onTvVolumeLevel;
  ev.volumeStep = onTvVolumeStep;
  tvBegin(ev);
}

// ---------------------------------------------------------------------------
// BOOT button: short press toggles the amplifier, 10 s erases WiFi and the web password.

static void buttonLoop() {
  static uint32_t pressedAt = 0;
  static bool wasPressed = false;
  bool pressed = digitalRead(BOOT_BUTTON_PIN) == LOW;

  if (pressed && !wasPressed) pressedAt = millis();
  if (!pressed && wasPressed) {
    uint32_t held = millis() - pressedAt;
    if (held >= 10000) {
      // Recovery: physical access resets the network and the web password.
      logEvent("BOOT button: erasing WiFi and web password");
      settings.webPassword = "";
      settings.save();
      homeSpan.processSerialCommand("X");
    } else if (held >= 40) {
      ampPower(!stateGet().ampOn, FROM_BUTTON);
    }
  }
  wasPressed = pressed;
}

static void networkWatch() {
  static uint32_t last = 0;
  static bool wasUp = false;
  if (millis() - last < 2000) return;
  last = millis();
  bool up = WiFi.status() == WL_CONNECTED;
  if (wasUp && !up) {
    stateSetNetwork(false, "", "");
    logEvent("WiFi lost");
  }
  wasUp = up;
}

// ---------------------------------------------------------------------------

// mbedTLS is built to allocate only from the small internal RAM, which Matter
// and Bluetooth also need: with Matter running, the TLS connection to the TV
// failed with "Memory allocation failed". Put its larger blocks in PSRAM.
static void *tlsCalloc(size_t n, size_t size) {
  void *p = nullptr;
  if (n * size >= 512) p = heap_caps_calloc(n, size, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
  if (!p) p = heap_caps_calloc(n, size, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
  return p;
}

static void tlsFree(void *p) { heap_caps_free(p); }

// "Black box": the part of loop() running now, kept across a restart (RTC
// memory is not cleared by a reset), so that after a watchdog restart the
// event log can say where the bridge was stuck.
enum Stage : uint8_t { ST_HOMESPAN = 1, ST_MATTER, ST_TV, ST_VOLUME, ST_DISCOVERY, ST_WEB, ST_MQTT, ST_GUARD, ST_UPDATE, ST_BUTTON, ST_NETWORK };
static const char *const STAGE_NAMES[] = {"?", "HomeKit", "Matter", "TV", "volume", "TV discovery", "web", "MQTT", "off guard", "updates", "button", "network"};
RTC_NOINIT_ATTR static uint32_t blackBoxMagic;
RTC_NOINIT_ATTR static uint8_t blackBoxStage;
static const uint32_t BLACK_BOX_MAGIC = 0x7B1D6E01;
static inline void stage(Stage s) { blackBoxStage = s; }

static void logRestartReason() {
  esp_reset_reason_t r = esp_reset_reason();
  const char *why = nullptr;
  switch (r) {
    case ESP_RST_TASK_WDT: why = "watchdog, the bridge was stuck"; break;
    case ESP_RST_INT_WDT: why = "interrupt watchdog"; break;
    case ESP_RST_WDT: why = "watchdog"; break;
    case ESP_RST_PANIC: why = "crash"; break;
    case ESP_RST_BROWNOUT: why = "power supply too weak (brownout)"; break;
    default: break;
  }
  if (why) {
    uint8_t st = blackBoxMagic == BLACK_BOX_MAGIC ? blackBoxStage : 0;
    logEvent("Previous restart: %s, in %s", why, STAGE_NAMES[st < sizeof(STAGE_NAMES) / sizeof(*STAGE_NAMES) ? st : 0]);
  }
  blackBoxMagic = BLACK_BOX_MAGIC;
  blackBoxStage = 0;
}

// Once, after everything started: free memory and settings space.
static void logResources() {
  nvs_stats_t nvs;
  bool nvsOk = nvs_get_stats(NULL, &nvs) == ESP_OK;
  logEvent("Memory: internal %u KB free (largest block %u KB), PSRAM %u KB free; settings %u of %u entries used",
           (unsigned)(heap_caps_get_free_size(MALLOC_CAP_INTERNAL) / 1024),
           (unsigned)(heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL) / 1024),
           (unsigned)(heap_caps_get_free_size(MALLOC_CAP_SPIRAM) / 1024), nvsOk ? (unsigned)nvs.used_entries : 0,
           nvsOk ? (unsigned)nvs.total_entries : 0);
}

void setup() {
  mbedtls_platform_set_calloc_free(tlsCalloc, tlsFree);  // before anything uses TLS
  consoleBegin();  // before anything prints: keeps the serial output for the web page
  pinMode(VBAT_PWR_PIN, OUTPUT);
  digitalWrite(VBAT_PWR_PIN, HIGH);   // stay on when running from battery
  pinMode(AUDIO_PWR_PIN, OUTPUT);
  digitalWrite(AUDIO_PWR_PIN, HIGH);  // audio codec not used
  pinMode(BOOT_BUTTON_PIN, INPUT_PULLUP);

  Serial.begin(115200);
  settings.load();
  stateSetTvConfigured(tvConfigured());
  ampBegin();

  // The setup access point password is random, so a neighbour cannot join the
  // access point and pick the WiFi network during setup.
  static const char ALPHABET[] = "abcdefghjkmnpqrstuvwxyz23456789";  // no 0/o, 1/l/i
  for (int i = 0; i < 8; i++) apPassword[i] = ALPHABET[esp_random() % (sizeof(ALPHABET) - 1)];
  apPassword[8] = 0;

  // HomeKit setup payload for the QR code on the display.
  HapQR qr;
  DisplaySetupInfo info;
  info.setupCode = settings.homekitCode;
  info.qrPayload = qr.get(strtoul(settings.homekitCode.c_str(), nullptr, 10), HOMEKIT_SETUP_ID,
                          (uint8_t)Category::Television);
  info.apSsid = AP_SSID;
  info.apPassword = apPassword;
  displayBegin(info);

  homeSpan.setPairingCode(settings.homekitCode.c_str());
  homeSpan.setQRID(HOMEKIT_SETUP_ID);
  homeSpan.setPortNum(HOMEKIT_PORT);
  homeSpan.setHostNameSuffix("");
  homeSpan.setSketchVersion(FW_VERSION);
  homeSpan.setLogLevel(1);  // pairing steps, visible in the web page "Serial log"
  homeSpan.setStatusCallback(onHomeSpanStatus);
  homeSpan.setPairCallback(onPaired);
  homeSpan.setConnectionCallback(onNetworkUp);
  // With several access points on the same network (mesh, repeaters) the
  // default fast scan joins the first one found, even with a poor signal;
  // scan every channel and join the strongest. A weak link loses the Bonjour
  // packets Apple Home needs to find the bridge.
  WiFi.setScanMethod(WIFI_ALL_CHANNEL_SCAN);
  // Station only. The WiFi driver remembers its last mode: after the setup
  // portal (access point + station) the access point came back on every boot,
  // and with two interfaces mDNS multicast left on the wrong one, so Apple
  // Home could not find the accessory. The portal sets its own mode.
  WiFi.mode(WIFI_STA);
  // Start mDNS now, before WiFi connects, so it follows the WiFi interface
  // from the start. Started by HomeSpan inside the "got IP" event, it
  // answered direct questions but never sent multicast announcements or
  // answers, so Apple Home could not find the accessory. HomeSpan's own
  // MDNS.begin() then finds it running and only adds its service.
  MDNS.begin(DEVICE_HOSTNAME);
  WiFi.setSortMethod(WIFI_CONNECT_AP_BY_SIGNAL);
  homeSpan.begin(Category::Television, settings.homekitName.c_str(), DEVICE_HOSTNAME, "TV IR Bridge");

  // Accessory details shown in the Home app (accessory settings). HomeKit has
  // no field for a link, so the web interface address goes in "Model".
  uint8_t mac[6];
  WiFi.macAddress(mac);
  char serial[18];
  snprintf(serial, sizeof(serial), "%02X:%02X:%02X:%02X:%02X:%02X", mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);
  new SpanAccessory();
  new Service::AccessoryInformation();
  new Characteristic::Identify();
  new Characteristic::Manufacturer("TV IR Bridge");
  new Characteristic::Model("http://" DEVICE_HOSTNAME ".local");
  new Characteristic::SerialNumber(serial);
  new Characteristic::FirmwareRevision(FW_VERSION);

  SpanService *input = new Service::InputSource();
  new Characteristic::ConfiguredName("TV");
  new Characteristic::Identifier(1);
  new Characteristic::IsConfigured(1);
  new Characteristic::CurrentVisibilityState(0);

  SpanService *speaker = new AmpSpeaker();
  (new AmpTelevision())->addLink(input)->addLink(speaker);

  logEvent("Started, firmware %s", FW_VERSION);
  logRestartReason();
  // If loop() stops for a minute (a blocking call that never returns), the
  // task watchdog restarts the board instead of leaving it stuck.
  homeSpan.enableWatchdog(60);
}

void loop() {
  stage(ST_HOMESPAN);
  homeSpan.poll();
  if (portalPending && !portalActive()) portalBegin(AP_SSID, apPassword);
  if (portalActive()) {
    portalLoop();
    buttonLoop();
    return;  // nothing else runs until WiFi is configured (the portal restarts the board)
  }
  // Matter starts once WiFi is up (HomeSpan manages WiFi), as its examples do.
  static bool matterStarted = false;
  if (!matterStarted && WiFi.status() == WL_CONNECTED) {
    matterStarted = true;
    stage(ST_MATTER);
    matterBegin();
  }
  stage(ST_MATTER);
  matterLoop();
  static uint32_t resourcesAt = 0;
  if (matterStarted && !resourcesAt) {
    resourcesAt = millis();
  } else if (resourcesAt && resourcesAt != 1 && millis() - resourcesAt > 15000) {
    resourcesAt = 1;  // logged
    logResources();
  }
  stage(ST_TV);
  tvLoop();
  stage(ST_VOLUME);
  ampVolumeLoop();  // right after the TV events, for the lowest delay
  stage(ST_DISCOVERY);
  tvDiscoveryLoop();
  stage(ST_WEB);
  webLoop();
  stage(ST_MQTT);
  mqttLoop();
  stage(ST_GUARD);
  ampGuardLoop();
  stage(ST_UPDATE);
  updaterLoop();
  stage(ST_BUTTON);
  buttonLoop();
  stage(ST_NETWORK);
  networkWatch();
}
