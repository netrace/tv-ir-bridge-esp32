#include "web.h"

#include <ArduinoJson.h>
#include <HomeSpan.h>
#include <Update.h>
#include <WebServer.h>
#include <WiFi.h>
#include <qrcode.h>

#include "amp.h"
#include "console_log.h"
#include "display.h"
#include "matter_bridge.h"
#include "mqtt.h"
#include "settings.h"
#include "state.h"
#include "tv_discovery.h"
#include "tv_source.h"
#include "updater.h"
#include "version.h"
#include "web_page.h"

static WebServer server(80);
static bool started = false;

// Actions that reboot or reset are run from webLoop(), after the reply is sent.
static String pendingAction;
static uint32_t pendingAt = 0;

// ---------------------------------------------------------------------------
// Access control
//
// * Host header must be the device itself (blocks DNS rebinding).
// * Requests that change something must carry "X-Bridge: 1". A page on another
//   site cannot add that header without a CORS preflight, which this server
//   never approves, so cross-site form posts (CSRF) are rejected.
// * Once a password is set, every request needs HTTP basic auth ("admin").
//   Until then pages can be read, but nothing can be changed except setting
//   the password itself.

static const char *COLLECT_HEADERS[] = {"X-Bridge"};

enum Access { ACCESS_READ, ACCESS_CHANGE, ACCESS_SET_PASSWORD };

static bool hostAllowed() {
  String host = server.hostHeader();
  int colon = host.indexOf(':');
  if (colon >= 0) host = host.substring(0, colon);
  host.toLowerCase();
  if (host.endsWith(".")) host.remove(host.length() - 1);
  return host == WiFi.localIP().toString() || host == DEVICE_HOSTNAME ||
         host == DEVICE_HOSTNAME ".local";
}

// Checks without sending anything (used by the upload handler).
static bool allowedQuiet(Access access) {
  if (!hostAllowed()) return false;
  if (access != ACCESS_READ && server.header("X-Bridge") != "1") return false;
  if (settings.webPassword.isEmpty()) return access != ACCESS_CHANGE;
  return server.authenticate("admin", settings.webPassword.c_str());
}

static bool allowed(Access access);

static void sendJson(int code, JsonDocument &doc) {
  String out;
  serializeJson(doc, out);
  server.send(code, "application/json", out);
}

static void sendError(int code, const char *msg) {
  JsonDocument doc;
  doc["error"] = msg;
  sendJson(code, doc);
}

static void sendOk(const char *message = nullptr, bool reboot = false) {
  JsonDocument doc;
  doc["ok"] = true;
  if (message) doc["message"] = message;
  doc["reboot"] = reboot;
  sendJson(200, doc);
}

static bool parseBody(JsonDocument &doc) {
  if (deserializeJson(doc, server.arg("plain"))) {
    sendError(400, "Invalid JSON");
    return false;
  }
  return true;
}

static bool allowed(Access access) {
  if (!hostAllowed()) {
    server.send(403, "text/plain", "Invalid host");
    return false;
  }
  if (access != ACCESS_READ && server.header("X-Bridge") != "1") {
    sendError(403, "Invalid request");
    return false;
  }
  if (settings.webPassword.isEmpty()) {
    if (access != ACCESS_CHANGE) return true;
    sendError(403, "Set a password first");
    return false;
  }
  if (server.authenticate("admin", settings.webPassword.c_str())) return true;
  server.requestAuthentication(BASIC_AUTH, "TV IR Bridge");
  return false;
}

static void schedule(const char *action, uint32_t delayMs = 500) {
  pendingAction = action;
  pendingAt = millis() + delayMs;
}

// ---------------------------------------------------------------------------

static void handleRoot() {
  if (!allowed(ACCESS_READ)) return;
  server.sendHeader("Content-Encoding", "gzip");
  server.sendHeader("Cache-Control", "no-cache");
  server.send_P(200, "text/html; charset=utf-8", (const char *)WEB_PAGE_GZ, WEB_PAGE_GZ_LEN);
}

static void handleStatus() {
  if (!allowed(ACCESS_READ)) return;
  BridgeState s = stateGet();
  JsonDocument doc;
  doc["ampOn"] = s.ampOn;
  doc["muted"] = s.muted;
  doc["tvConfigured"] = s.tvConfigured;
  doc["tvConnected"] = s.tvConnected;
  doc["tvPairingPrompt"] = s.tvPairingPrompt;
  doc["tvVolume"] = s.tvVolume;
  doc["homekitPaired"] = s.homekitPaired;
  updaterJson(doc["update"].to<JsonObject>());
#if WITH_MATTER
  JsonObject matter = doc["matter"].to<JsonObject>();  // absent on boards without Matter
  matter["paired"] = matterPaired();
  String code = matterPairingCode();
  matter["code"] = code.length() == 11 ? code.substring(0, 4) + "-" + code.substring(4, 7) + "-" + code.substring(7) : code;
#endif
  doc["ip"] = s.ip;
  doc["hostname"] = s.hostname;
  doc["rssi"] = WiFi.RSSI();
  doc["mqtt"] = mqttStatusText();
  doc["passwordSet"] = !settings.webPassword.isEmpty();
  doc["heap"] = ESP.getFreeHeap();
  doc["uptime"] = millis() / 1000;
  doc["log"] = serialized(logJson());
  sendJson(200, doc);
}

// ---------------------------------------------------------------------------
// Controlled device: name, IR protocol, codes (null = not available), output.

static void writeDevice(JsonObject d) {
  const IrProtocol &p = settings.irProtocol;
  d["name"] = settings.deviceName;
  d["modulated"] = settings.irModulated;
  d["inverted"] = settings.irInverted;
  JsonObject pr = d["protocol"].to<JsonObject>();
  pr["headerMark"] = p.headerMark;
  pr["headerSpace"] = p.headerSpace;
  pr["oneMark"] = p.oneMark;
  pr["oneSpace"] = p.oneSpace;
  pr["zeroMark"] = p.zeroMark;
  pr["zeroSpace"] = p.zeroSpace;
  pr["trailMark"] = p.trailMark;
  pr["bits"] = p.bits;
  pr["frames"] = p.frames;
  pr["constLength"] = p.constLength;
  pr["gapUs"] = p.gapUs;
  pr["carrierHz"] = p.carrierHz;
  pr["repeatMark"] = p.repeatMark;
  pr["repeatSpace"] = p.repeatSpace;
  pr["repeatHeader"] = p.repeatHeader;
  JsonObject codes = d["codes"].to<JsonObject>();
  for (int i = 0; i < IR_COMMAND_COUNT; i++) {
    if (settings.hasIr((IrCommand)i)) {
      codes[IR_COMMAND_KEYS[i]] = settings.ir[i];
    } else {
      codes[IR_COMMAND_KEYS[i]] = nullptr;
    }
  }
}

static bool inRange(JsonVariantConst v, uint32_t lo, uint32_t hi) {
  if (!v.is<uint32_t>()) return false;
  uint32_t x = v.as<uint32_t>();
  return x >= lo && x <= hi;
}

// Validates everything first, then applies. Returns an error message or nullptr.
static const char *readDevice(JsonObjectConst d) {
  String name = d["name"] | "";
  name.trim();
  if (name.isEmpty() || name.length() > 40) return "Invalid device name (1-40 characters)";

  JsonObjectConst pr = d["protocol"];
  if (!pr) return "IR protocol missing";
  if (!inRange(pr["headerMark"], 0, 30000) || !inRange(pr["headerSpace"], 0, 30000) ||
      !inRange(pr["trailMark"], 0, 30000))
    return "Invalid header or trailing pulse timing (0-30000 us)";
  if (!inRange(pr["oneMark"], 50, 30000) || !inRange(pr["oneSpace"], 50, 30000) ||
      !inRange(pr["zeroMark"], 50, 30000) || !inRange(pr["zeroSpace"], 50, 30000))
    return "Invalid bit timing (50-30000 us)";
  if (!inRange(pr["bits"], 1, 32)) return "Invalid number of bits (1-32)";
  if (!inRange(pr["frames"], 1, 5)) return "Invalid frames per command (1-5)";
  if (!inRange(pr["gapUs"], 0, 500000)) return "Invalid gap (0-500000 us)";
  if (!inRange(pr["carrierHz"], 20000, 60000)) return "Invalid carrier (20000-60000 Hz)";
  // Repeat frame: optional, both 0 = none.
  JsonVariantConst rm = pr["repeatMark"], rs = pr["repeatSpace"];
  bool hasRepeat = !rm.isNull() && rm.as<uint32_t>() != 0;
  if (hasRepeat && (!inRange(rm, 50, 30000) || !inRange(rs, 50, 30000)))
    return "Invalid repeat frame timing (50-30000 us)";

  IrProtocol p;
  p.headerMark = pr["headerMark"];
  p.headerSpace = pr["headerSpace"];
  p.oneMark = pr["oneMark"];
  p.oneSpace = pr["oneSpace"];
  p.zeroMark = pr["zeroMark"];
  p.zeroSpace = pr["zeroSpace"];
  p.trailMark = pr["trailMark"];
  p.bits = pr["bits"];
  p.frames = pr["frames"];
  p.constLength = pr["constLength"] | true;
  p.gapUs = pr["gapUs"];
  p.carrierHz = pr["carrierHz"];
  p.repeatMark = hasRepeat ? rm.as<uint16_t>() : 0;
  p.repeatSpace = hasRepeat ? rs.as<uint16_t>() : 0;
  p.repeatHeader = hasRepeat && (pr["repeatHeader"] | false);

  uint32_t codes[IR_COMMAND_COUNT];
  uint16_t present = 0;
  JsonObjectConst c = d["codes"];
  for (int i = 0; i < IR_COMMAND_COUNT; i++) {
    JsonVariantConst v = c[IR_COMMAND_KEYS[i]];
    codes[i] = 0;
    if (v.isNull()) continue;
    if (!v.is<uint32_t>()) return "Invalid IR code";
    codes[i] = v.as<uint32_t>();
    if (p.bits < 32 && (codes[i] >> p.bits)) return "An IR code has more bits than the protocol";
    present |= 1u << i;
  }

  settings.deviceName = name;
  settings.irProtocol = p;
  memcpy(settings.ir, codes, sizeof(codes));
  settings.irPresent = present;
  settings.irModulated = d["modulated"] | settings.irModulated;
  settings.irInverted = d["inverted"] | settings.irInverted;
  return nullptr;
}

static void handleGetSettings() {
  if (!allowed(ACCESS_READ)) return;
  JsonDocument doc;
  doc["tvType"] = settings.tvType;
  JsonArray types = doc["tvTypes"].to<JsonArray>();
  for (size_t i = 0; i < TV_TYPE_COUNT; i++) {
    JsonObject t = types.add<JsonObject>();
    t["id"] = TV_TYPES[i].id;
    t["name"] = TV_TYPES[i].name;
    t["defaultPort"] = TV_TYPES[i].defaultPort;
    t["hasPairing"] = TV_TYPES[i].hasPairing;
    t["discovery"] = TV_TYPES[i].ssdpTarget != nullptr;
  }
  doc["tvHost"] = settings.tvHost;
  doc["tvPort"] = settings.tvPort;
  doc["homekitName"] = settings.homekitName;
  doc["homekitCode"] = settings.homekitCode;
  writeDevice(doc["device"].to<JsonObject>());
  doc["mqttEnabled"] = settings.mqttEnabled;
  doc["mqttHost"] = settings.mqttHost;
  doc["mqttPort"] = settings.mqttPort;
  doc["mqttUser"] = settings.mqttUser;
  doc["mqttPrefix"] = settings.mqttPrefix;
  doc["volumeReleaseMs"] = settings.volumeReleaseMs;
  doc["updateMode"] = settings.updateMode;
  doc["guardEnabled"] = settings.guardEnabled;
  doc["guardMinutes"] = settings.guardMinutes;
  doc["guardRespectManual"] = settings.guardRespectManual;
  doc["version"] = FW_VERSION;
  sendJson(200, doc);
}

static void handlePostSettings() {
  if (!allowed(ACCESS_CHANGE)) return;
  JsonDocument doc;
  if (!parseBody(doc)) return;

  String type = doc["tvType"] | settings.tvType;
  if (!tvTypeFind(type.c_str())) return sendError(400, "Unknown TV type");
  String host = doc["tvHost"] | settings.tvHost;
  host.trim();
  uint16_t port = doc["tvPort"] | settings.tvPort;
  String name = doc["homekitName"] | settings.homekitName;
  name.trim();
  if (port == 0) return sendError(400, "Invalid port");
  if (name.isEmpty() || name.length() > 32) return sendError(400, "Invalid name (1-32 characters)");
  int release = doc["volumeReleaseMs"] | (int)settings.volumeReleaseMs;
  if (release < 100 || release > 2000) return sendError(400, "Invalid volume release time (100-2000 ms)");

  bool reboot = type != settings.tvType || host != settings.tvHost || port != settings.tvPort ||
                name != settings.homekitName;
  settings.tvType = type;
  settings.tvHost = host;
  settings.tvPort = port;
  settings.homekitName = name;

  if (doc["device"].is<JsonObject>()) {
    const char *err = readDevice(doc["device"]);
    if (err) return sendError(400, err);
  }
  bool mqttChanged = false;
  if (doc["mqttEnabled"].is<bool>()) {
    String mqHost = doc["mqttHost"] | settings.mqttHost;
    mqHost.trim();
    String mqUser = doc["mqttUser"] | settings.mqttUser;
    String mqPrefix = doc["mqttPrefix"] | settings.mqttPrefix;
    mqPrefix.trim();
    if (mqPrefix.isEmpty()) mqPrefix = "homeassistant";
    uint16_t mqPort = doc["mqttPort"] | settings.mqttPort;
    bool mqOn = doc["mqttEnabled"];
    if (mqOn && mqHost.isEmpty()) return sendError(400, "MQTT broker address missing");
    mqttChanged = mqOn != settings.mqttEnabled || mqHost != settings.mqttHost ||
                  mqPort != settings.mqttPort || mqUser != settings.mqttUser ||
                  mqPrefix != settings.mqttPrefix || doc["mqttPassword"].is<const char *>();
    settings.mqttEnabled = mqOn;
    settings.mqttHost = mqHost;
    settings.mqttPort = mqPort;
    settings.mqttUser = mqUser;
    settings.mqttPrefix = mqPrefix;
    if (doc["mqttPassword"].is<const char *>()) settings.mqttPassword = doc["mqttPassword"].as<String>();
  }
  settings.volumeReleaseMs = release;
  if (doc["updateMode"].is<int>()) {
    int mode = doc["updateMode"];
    if (mode < UPDATE_OFF || mode > UPDATE_AUTO) return sendError(400, "Invalid update mode");
    settings.updateMode = mode;
  }
  if (doc["guardMinutes"].is<int>()) {
    int minutes = doc["guardMinutes"];
    if (minutes < 1 || minutes > 240) return sendError(400, "Invalid off guard interval (1-240 minutes)");
    settings.guardMinutes = minutes;
  }
  settings.guardEnabled = doc["guardEnabled"] | settings.guardEnabled;
  settings.guardRespectManual = doc["guardRespectManual"] | settings.guardRespectManual;
  settings.save();
  ampApplyIrOutput();
  if (mqttChanged) mqttRestart();
  logEvent("Settings saved from the web");

  sendOk(nullptr, reboot);
  if (reboot) schedule("reboot", 1000);
}

static void handleIr() {
  if (!allowed(ACCESS_CHANGE)) return;
  JsonDocument doc;
  if (!parseBody(doc)) return;
  const char *cmd = doc["cmd"] | "";
  if (!strcmp(cmd, "amp_on")) ampPower(true, FROM_WEB);
  else if (!strcmp(cmd, "amp_off")) ampPower(false, FROM_WEB);
  else if (!strcmp(cmd, "vol_up")) ampVolume(true, FROM_WEB);
  else if (!strcmp(cmd, "vol_down")) ampVolume(false, FROM_WEB);
  else if (!strcmp(cmd, "mute_on")) ampMute(true, FROM_WEB);
  else if (!strcmp(cmd, "mute_off")) ampMute(false, FROM_WEB);
  else if (!strcmp(cmd, "amp_toggle")) ampSendRaw(IR_AMP_TOGGLE);
  else if (!strcmp(cmd, "mute_toggle")) ampSendRaw(IR_MUTE_TOGGLE);
  else return sendError(400, "Unknown command");
  sendOk();
}

static void handleAction() {
  if (!allowed(ACCESS_CHANGE)) return;
  JsonDocument doc;
  if (!parseBody(doc)) return;
  String a = doc["action"] | "";

  if (a == "display_refresh") {
    displayForceFull();
    sendOk("Display refreshed");
  } else if (a == "tv_forget") {
    tvForgetPairing();
    sendOk("Accept the new request on the TV");
  } else if (a == "ir_defaults") {
    bool modulated = settings.irModulated, inverted = settings.irInverted;
    settings.resetDevice();
    settings.irModulated = modulated;  // wiring does not change
    settings.irInverted = inverted;
    settings.save();
    ampApplyIrOutput();
    sendOk("Cambridge Audio 540R restored");
  } else if (a == "homekit_newcode") {
    settings.homekitCode = Settings::randomSetupCode();
    settings.save();
    logEvent("New HomeKit setup code generated");
    sendOk("New code, restarting…", true);
    schedule("reboot", 1000);
  } else if (a == "update_check") {
    updaterCheckNow();
    sendOk("Checking for updates…");
  } else if (a == "update_install") {
    updaterInstallNow();
    sendOk("Downloading the update, the bridge restarts when done");
  } else if (a == "matter_unpair" && WITH_MATTER) {
    sendOk("Matter pairing erased, restarting…", true);
    schedule("matter_unpair");
  } else if (a == "reboot" || a == "homekit_unpair" || a == "wifi_reset" || a == "factory") {
    sendOk("Done, restarting…", true);
    schedule(a.c_str());
  } else {
    sendError(400, "Unknown action");
  }
}

static void handlePassword() {
  if (!allowed(ACCESS_SET_PASSWORD)) return;
  JsonDocument doc;
  if (!parseBody(doc)) return;
  String pwd = doc["password"] | "";
  if (pwd.length() < 8 || pwd.length() > 64) return sendError(400, "The password must be 8 to 64 characters long");
  for (char c : pwd) {
    if (c < 0x20 || c == 0x7F) return sendError(400, "The password contains invalid characters");
  }
  settings.webPassword = pwd;
  settings.save();
  logEvent("Web interface password set");
  sendOk("Password saved");
}

// POST {"tvType":"lg_webos"} starts a discovery; GET returns its state and results.
static void handleDiscoverStart() {
  if (!allowed(ACCESS_CHANGE)) return;
  JsonDocument doc;
  if (!parseBody(doc)) return;
  const TvType *type = tvTypeFind(doc["tvType"] | settings.tvType.c_str());
  if (!type || !type->ssdpTarget) return sendError(400, "This TV type has no network discovery");
  tvDiscoveryStart(*type);
  sendOk();
}

static void handleDiscoverResult() {
  if (!allowed(ACCESS_READ)) return;
  JsonDocument doc;
  tvDiscoveryJson(doc.to<JsonObject>());
  sendJson(200, doc);
}

// Apple Home setup QR code, as an SVG image: same payload as on the display.
static String qrSvg;

static void qrToSvg(esp_qrcode_handle_t qr) {
  int size = esp_qrcode_get_size(qr), n = size + 8;  // 4 modules of quiet zone
  qrSvg = "<svg xmlns=\"http://www.w3.org/2000/svg\" viewBox=\"0 0 " + String(n) + " " + String(n) +
          "\" shape-rendering=\"crispEdges\"><rect width=\"100%\" height=\"100%\" fill=\"#fff\"/><path fill=\"#000\" d=\"";
  for (int y = 0; y < size; y++)
    for (int x = 0; x < size; x++)
      if (esp_qrcode_get_module(qr, x, y)) qrSvg += "M" + String(x + 4) + " " + String(y + 4) + "h1v1h-1z";
  qrSvg += "\"/></svg>";
}

static void sendQr(const char *payload) {
  qrSvg = "";
  esp_qrcode_config_t cfg = ESP_QRCODE_CONFIG_DEFAULT();
  cfg.display_func = qrToSvg;
  cfg.qrcode_ecc_level = ESP_QRCODE_ECC_MED;
  esp_qrcode_generate(&cfg, payload);
  if (qrSvg.isEmpty()) return sendError(500, "QR code not available");
  server.sendHeader("Cache-Control", "no-store");
  server.send(200, "image/svg+xml", qrSvg);
  qrSvg = String();  // free the memory
}

static void handleHomekitQr() {
  if (!allowed(ACCESS_READ)) return;
  HapQR hap;
  sendQr(hap.get(strtoul(settings.homekitCode.c_str(), nullptr, 10), HOMEKIT_SETUP_ID,
                 (uint8_t)Category::Television));
}

// Matter onboarding QR code ("MT:..."), for the Alexa or Google Home app.
static void handleMatterQr() {
  if (!allowed(ACCESS_READ)) return;
  String payload = matterQrPayload();
  if (payload.isEmpty()) return sendError(404, "Matter not available");
  sendQr(payload.c_str());
}

// Last few kilobytes of the serial output (HomeSpan pairing steps and more).
static void handleConsole() {
  if (!allowed(ACCESS_READ)) return;
  server.sendHeader("Cache-Control", "no-store");
  server.send(200, "text/plain; charset=utf-8", consoleText());
}

static void handleUpdateDone() {
  if (!allowed(ACCESS_CHANGE)) return;
  if (!Update.isFinished() || Update.hasError()) {
    server.send(500, "text/plain", Update.hasError() ? Update.errorString() : "No firmware received");
    return;
  }
  server.send(200, "text/plain", "OK");
  logEvent("Firmware updated from the web");
  schedule("reboot", 1000);
}

static void handleUpdateUpload() {
  HTTPUpload &up = server.upload();
  if (up.status == UPLOAD_FILE_START) {
    if (!allowedQuiet(ACCESS_CHANGE)) return;
    logEvent("Firmware update: %s", up.filename.c_str());
    displayForceFull();
    Update.begin(UPDATE_SIZE_UNKNOWN, U_FLASH);
  } else if (up.status == UPLOAD_FILE_WRITE) {
    if (Update.isRunning()) Update.write(up.buf, up.currentSize);
  } else if (up.status == UPLOAD_FILE_END) {
    if (Update.isRunning()) Update.end(true);
  } else if (up.status == UPLOAD_FILE_ABORTED) {
    Update.abort();
  }
}

// ---------------------------------------------------------------------------

void webBegin() {
  if (started) return;
  started = true;
  server.on("/", HTTP_GET, handleRoot);
  server.on("/api/status", HTTP_GET, handleStatus);
  server.on("/api/settings", HTTP_GET, handleGetSettings);
  server.on("/api/settings", HTTP_POST, handlePostSettings);
  server.on("/api/ir", HTTP_POST, handleIr);
  server.on("/api/action", HTTP_POST, handleAction);
  server.on("/api/password", HTTP_POST, handlePassword);
  server.on("/api/tv/discover", HTTP_POST, handleDiscoverStart);
  server.on("/api/tv/discover", HTTP_GET, handleDiscoverResult);
  server.on("/api/console", HTTP_GET, handleConsole);
  server.on("/api/homekit/qr.svg", HTTP_GET, handleHomekitQr);
  server.on("/api/matter/qr.svg", HTTP_GET, handleMatterQr);
  server.on("/update", HTTP_POST, handleUpdateDone, handleUpdateUpload);
  server.onNotFound([] { server.send(404, "text/plain", "Not found"); });
  server.collectHeaders(COLLECT_HEADERS, 1);
  server.begin();
  logEvent("Web interface started");
}

void webLoop() {
  if (!started) return;
  server.handleClient();

  if (pendingAction.length() && (int32_t)(millis() - pendingAt) >= 0) {
    String a = pendingAction;
    pendingAction = "";
    if (a == "reboot") {
      ESP.restart();
    } else if (a == "homekit_unpair") {
      logEvent("Unpaired from HomeKit");
      homeSpan.processSerialCommand("U");  // remove all HomeKit controllers
      ESP.restart();
    } else if (a == "matter_unpair") {
      matterUnpair();  // erases the Matter pairing and restarts
    } else if (a == "wifi_reset") {
      homeSpan.processSerialCommand("X");  // erase WiFi credentials and restart
    } else if (a == "factory") {
      homeSpan.processSerialCommand("E");  // erase all NVS data and restart
    }
  }
}
