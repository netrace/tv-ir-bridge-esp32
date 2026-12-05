#include "updater.h"

#include <HTTPClient.h>
#include <HomeSpan.h>
#include <NetworkClientSecure.h>
#include <Update.h>
#include <WiFi.h>

#include "settings.h"
#include "state.h"
#include "version.h"

// Root certificates bundled in the framework (Mozilla list), used for GitHub.
extern const uint8_t _binary_x509_crt_bundle_start[] asm("_binary_x509_crt_bundle_start");
extern const uint8_t _binary_x509_crt_bundle_end[] asm("_binary_x509_crt_bundle_end");

namespace {

const char ASSET[] = "tv-ir-bridge-v2-firmware.bin";
const uint32_t FIRST_CHECK_MS = 2 * 60 * 1000UL;
const uint32_t CHECK_EVERY_MS = 24 * 60 * 60 * 1000UL;
const uint32_t RETRY_MS = 60 * 60 * 1000UL;  // after a failed check

String latest;     // tag of the latest release, e.g. "v0.10.0"
String assetUrl;   // download URL of the firmware asset
String pageUrl;    // release page
String lastError;
bool available = false;
bool checkRequested = false;
bool installRequested = false;
bool installing = false;
bool notified = false;
uint32_t nextCheck = FIRST_CHECK_MS;

// "v1.2.3" or "1.2.3" -> 1002003; 0 if it does not parse.
uint32_t versionNumber(const String &v) {
  unsigned a = 0, b = 0, c = 0;
  const char *s = v.c_str();
  if (*s == 'v' || *s == 'V') s++;
  if (sscanf(s, "%u.%u.%u", &a, &b, &c) < 2) return 0;
  return a * 1000000UL + b * 1000UL + c;
}

void secure(NetworkClientSecure &client) {
  client.setCACertBundle(_binary_x509_crt_bundle_start, _binary_x509_crt_bundle_end - _binary_x509_crt_bundle_start);
  client.setTimeout(15);
}

void check() {
  NetworkClientSecure client;
  secure(client);
  HTTPClient http;
  http.setTimeout(15000);
  http.setUserAgent("tv-ir-bridge/" FW_VERSION);
  if (!http.begin(client, "https://api.github.com/repos/" FW_REPO "/releases/latest")) {
    lastError = "cannot reach GitHub";
    return;
  }
  http.addHeader("Accept", "application/vnd.github+json");
  int code = http.GET();
  if (code != 200) {
    lastError = code < 0 ? HTTPClient::errorToString(code) : "GitHub answered " + String(code);
    http.end();
    return;
  }
  String body = http.getString();
  http.end();

  JsonDocument filter;
  filter["tag_name"] = true;
  filter["html_url"] = true;
  filter["assets"][0]["name"] = true;
  filter["assets"][0]["browser_download_url"] = true;
  JsonDocument doc;
  if (deserializeJson(doc, body, DeserializationOption::Filter(filter))) {
    lastError = "unexpected answer from GitHub";
    return;
  }
  latest = doc["tag_name"] | "";
  pageUrl = doc["html_url"] | "";
  assetUrl = "";
  for (JsonObject a : doc["assets"].as<JsonArray>()) {
    if (strcmp(a["name"] | "", ASSET) == 0) assetUrl = a["browser_download_url"] | "";
  }
  lastError = "";
  available = versionNumber(latest) > versionNumber(FW_VERSION) && assetUrl.startsWith("https://github.com/" FW_REPO "/");
  if (available && !notified) {
    notified = true;
    logEvent("Update available: %s (installed %s)", latest.c_str(), FW_VERSION);
  }
}

void install() {
  if (!available) return;
  installing = true;
  logEvent("Update: installing %s", latest.c_str());
  NetworkClientSecure client;
  secure(client);
  HTTPClient http;
  http.setTimeout(20000);
  http.setUserAgent("tv-ir-bridge/" FW_VERSION);
  http.setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);  // GitHub redirects to its file host
  String error;
  if (!http.begin(client, assetUrl)) {
    error = "cannot reach GitHub";
  } else {
    int code = http.GET();
    int size = http.getSize();
    if (code != 200) {
      error = code < 0 ? HTTPClient::errorToString(code) : "download answered " + String(code);
    } else if (size <= 0) {
      error = "unknown file size";
    } else if (!Update.begin(size)) {
      error = String("no room for the update: ") + Update.errorString();
    } else {
      // Copy in blocks, feeding the watchdog: a download takes tens of seconds.
      NetworkClient *stream = http.getStreamPtr();
      static uint8_t block[2048];
      size_t written = 0;
      uint32_t lastData = millis();
      while (written < (size_t)size && millis() - lastData < 20000) {
        homeSpan.resetWatchdog();
        size_t n = stream->available();
        if (!n) {
          delay(2);
          continue;
        }
        n = stream->readBytes(block, n < sizeof(block) ? n : sizeof(block));
        if (Update.write(block, n) != n) break;
        written += n;
        lastData = millis();
      }
      if (written != (size_t)size || !Update.end(true)) {
        error = String("download failed: ") + Update.errorString();
        Update.abort();
      }
    }
    http.end();
  }
  if (error.isEmpty()) {
    logEvent("Update: %s installed, restarting", latest.c_str());
    delay(500);
    ESP.restart();
  }
  installing = false;
  lastError = error;
  logEvent("Update failed: %s", error.c_str());
}

}  // namespace

void updaterCheckNow() { checkRequested = true; }

void updaterInstallNow() { installRequested = true; }

void updaterLoop() {
  if (WiFi.status() != WL_CONNECTED || installing) return;
  if (installRequested) {
    installRequested = false;
    install();
    return;
  }
  bool due = settings.updateMode != UPDATE_OFF && (int32_t)(millis() - nextCheck) >= 0;
  if (checkRequested || due) {
    checkRequested = false;
    check();
    nextCheck = millis() + (lastError.isEmpty() ? CHECK_EVERY_MS : RETRY_MS);
  }
  // Automatic mode: install while the TV is off, so nothing is interrupted.
  // A failed install is not retried until the next check finds it again.
  if (settings.updateMode == UPDATE_AUTO && available && lastError.isEmpty() && !stateGet().tvConnected) install();
}

void updaterJson(JsonObject out) {
  out["installed"] = FW_VERSION;
  out["latest"] = latest;
  out["available"] = available;
  out["older"] = latest.length() && versionNumber(latest) < versionNumber(FW_VERSION);  // e.g. a development build
  out["installing"] = installing || installRequested;
  out["checking"] = checkRequested;
  out["error"] = lastError;
  out["url"] = pageUrl;
  out["mode"] = settings.updateMode;
}
