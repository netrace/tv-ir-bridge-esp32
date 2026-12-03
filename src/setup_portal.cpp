#include "setup_portal.h"

#include <ArduinoJson.h>
#include <DNSServer.h>
#include <HomeSpan.h>
#include <WebServer.h>
#include <WiFi.h>

#include "setup_page.h"
#include "state.h"

static WebServer server(80);
static DNSServer dns;
static bool active = false;

enum ConnectState { IDLE, CONNECTING, CONNECTED, FAILED };
static ConnectState connectState = IDLE;
static String trySsid, tryPassword;
static uint32_t connectStarted = 0;
static uint32_t restartAt = 0;
static volatile uint8_t lastDisconnectReason = 0;
static const uint32_t CONNECT_TIMEOUT_MS = 20000;

static void sendJson(int code, JsonDocument &doc) {
  String out;
  serializeJson(doc, out);
  server.sendHeader("Cache-Control", "no-store");
  server.send(code, "application/json", out);
}

static void sendPage() {
  server.sendHeader("Content-Encoding", "gzip");
  server.sendHeader("Cache-Control", "no-store");
  server.send_P(200, "text/html; charset=utf-8", (const char *)SETUP_PAGE_GZ, SETUP_PAGE_GZ_LEN);
}

// Anything addressed to another host (phone connectivity checks included)
// is redirected to the setup page, which makes phones show it by themselves.
static void redirectOrPage() {
  String ap = WiFi.softAPIP().toString();
  if (server.hostHeader() != ap) {
    server.sendHeader("Location", "http://" + ap + "/", true);
    server.send(302, "text/plain", "");
    return;
  }
  if (server.uri() == "/") return sendPage();
  server.send(404, "text/plain", "Not found");
}

static void handleScan() {
  JsonDocument doc;
  int n = WiFi.scanComplete();
  if (n == WIFI_SCAN_FAILED) {
    WiFi.scanNetworks(true);  // start an asynchronous scan
    doc["scanning"] = true;
    return sendJson(200, doc);
  }
  if (n == WIFI_SCAN_RUNNING) {
    doc["scanning"] = true;
    return sendJson(200, doc);
  }
  doc["scanning"] = false;
  JsonArray list = doc["networks"].to<JsonArray>();
  for (int i = 0; i < n; i++) {
    String ssid = WiFi.SSID(i);
    if (ssid.isEmpty()) continue;
    bool duplicate = false;  // mesh networks repeat the same name: keep the strongest
    for (JsonObject other : list) {
      if (ssid == other["ssid"].as<const char *>()) {
        if (WiFi.RSSI(i) > other["rssi"].as<int>()) other["rssi"] = WiFi.RSSI(i);
        duplicate = true;
        break;
      }
    }
    if (duplicate) continue;
    JsonObject net = list.add<JsonObject>();
    net["ssid"] = ssid;
    net["rssi"] = WiFi.RSSI(i);
    net["secure"] = WiFi.encryptionType(i) != WIFI_AUTH_OPEN;
  }
  WiFi.scanDelete();  // the next request starts a fresh scan
  sendJson(200, doc);
}

static void handleConnect() {
  JsonDocument body, doc;
  if (deserializeJson(body, server.arg("plain"))) {
    doc["error"] = "Invalid request";
    return sendJson(400, doc);
  }
  String ssid = body["ssid"] | "";
  String password = body["password"] | "";
  if (ssid.isEmpty() || ssid.length() > 32) {
    doc["error"] = "The network name must be 1 to 32 characters long";
    return sendJson(400, doc);
  }
  if (password.length() > 63 || (password.length() > 0 && password.length() < 8)) {
    doc["error"] = "WiFi passwords are 8 to 63 characters long (or empty for an open network)";
    return sendJson(400, doc);
  }
  trySsid = ssid;
  tryPassword = password;
  lastDisconnectReason = 0;
  connectState = CONNECTING;
  connectStarted = millis();
  WiFi.disconnect(false, false);
  WiFi.begin(trySsid.c_str(), tryPassword.c_str());
  logEvent("Setup: trying WiFi network %s", trySsid.c_str());
  doc["ok"] = true;
  sendJson(200, doc);
}

static const char *failureText() {
  switch (lastDisconnectReason) {
    case WIFI_REASON_NO_AP_FOUND:
      return "Network not found: check the name, and that it is a 2.4 GHz network in range";
    case WIFI_REASON_AUTH_FAIL:
    case WIFI_REASON_4WAY_HANDSHAKE_TIMEOUT:
    case WIFI_REASON_HANDSHAKE_TIMEOUT:
    case WIFI_REASON_AUTH_EXPIRE:
      return "Wrong password";
    default:
      return "Could not connect: check the password and that the network is in range";
  }
}

static void handleState() {
  JsonDocument doc;
  doc["ssid"] = trySsid;
  switch (connectState) {
    case IDLE: doc["state"] = "idle"; break;
    case CONNECTING: doc["state"] = "connecting"; break;
    case CONNECTED:
      doc["state"] = "connected";
      doc["ip"] = WiFi.localIP().toString();
      break;
    case FAILED:
      doc["state"] = "failed";
      doc["error"] = failureText();
      break;
  }
  sendJson(200, doc);
}

void portalBegin(const char *apSsid, const char *apPassword) {
  if (active) return;
  active = true;

  WiFi.onEvent(
      [](arduino_event_id_t, arduino_event_info_t info) {
        lastDisconnectReason = info.wifi_sta_disconnected.reason;
      },
      ARDUINO_EVENT_WIFI_STA_DISCONNECTED);

  WiFi.mode(WIFI_AP_STA);
  WiFi.softAP(apSsid, apPassword);
  delay(100);
  IPAddress ip = WiFi.softAPIP();
  dns.setErrorReplyCode(DNSReplyCode::NoError);
  dns.start(53, "*", ip);

  server.on("/", HTTP_GET, redirectOrPage);
  server.on("/scan", HTTP_GET, handleScan);
  server.on("/connect", HTTP_POST, handleConnect);
  server.on("/state", HTTP_GET, handleState);
  server.onNotFound(redirectOrPage);
  server.begin();

  WiFi.scanNetworks(true);  // have a list ready when the page opens
  logEvent("Setup network %s open at %s", apSsid, ip.toString().c_str());
}

bool portalActive() {
  return active;
}

void portalLoop() {
  if (!active) return;
  dns.processNextRequest();
  server.handleClient();

  if (connectState == CONNECTING) {
    if (WiFi.status() == WL_CONNECTED) {
      connectState = CONNECTED;
      logEvent("Setup: connected to %s, restarting shortly", trySsid.c_str());
      restartAt = millis() + 6000;  // leave the page time to show the result
    } else if (millis() - connectStarted > CONNECT_TIMEOUT_MS ||
               (lastDisconnectReason != 0 && millis() - connectStarted > 4000 &&
                (lastDisconnectReason == WIFI_REASON_NO_AP_FOUND || lastDisconnectReason == WIFI_REASON_AUTH_FAIL ||
                 lastDisconnectReason == WIFI_REASON_4WAY_HANDSHAKE_TIMEOUT))) {
      connectState = FAILED;
      WiFi.disconnect(false, false);
      logEvent("Setup: could not connect to %s (reason %u)", trySsid.c_str(), lastDisconnectReason);
    }
  }

  if (restartAt && (int32_t)(millis() - restartAt) >= 0) {
    // Saved only now: once HomeSpan has credentials it starts its own WiFi
    // handling and services, which must not run next to the portal.
    homeSpan.setWifiCredentials(trySsid.c_str(), tryPassword.c_str());  // stored in NVS by HomeSpan
    // The WiFi driver stores its mode: leave station only, or the setup access
    // point would come back after the restart.
    WiFi.softAPdisconnect(true);
    WiFi.mode(WIFI_STA);
    ESP.restart();
  }
}
