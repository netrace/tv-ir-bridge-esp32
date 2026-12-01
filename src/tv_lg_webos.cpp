#include "tv_lg_webos.h"

#include <ArduinoJson.h>

#include "lg_manifest.h"
#include "state.h"

LgWebOsSource *LgWebOsSource::instance_ = nullptr;

static const char REGISTER_ID[] = "register_0";
static const char VOLUME_ID[] = "volume_sub";
static const uint32_t RECONNECT_MS = 5000;

void LgWebOsSource::begin(const TvConfig &config, const TvEvents &events) {
  if (started_ || !config.host || !*config.host) return;
  started_ = true;
  instance_ = this;
  ev_ = events;

  prefs_.begin("lgtv", false);
  clientKey_ = prefs_.getString("client-key", "");
  logEvent(clientKey_.length() ? "TV: pairing key found" : "TV: pairing needed");

  // No CA or fingerprint: the TV certificate is self signed, so it is not verified.
  ws_.beginSSL(config.host, config.port, "/");
  ws_.onEvent(onEvent);
  ws_.setReconnectInterval(RECONNECT_MS);
  // Detect a TV that disappears without closing the socket.
  ws_.enableHeartbeat(20000, 10000, 2);
}

void LgWebOsSource::loop() {
  if (started_) ws_.loop();
}

void LgWebOsSource::forgetPairing() {
  clientKey_ = "";
  if (started_) {
    prefs_.remove("client-key");
    ws_.disconnect();  // reconnects and asks for authorization again
  } else {
    Preferences p;
    p.begin("lgtv", false);
    p.remove("client-key");
    p.end();
  }
  logEvent("TV: pairing key erased");
}

void LgWebOsSource::onEvent(WStype_t type, uint8_t *payload, size_t length) {
  switch (type) {
    case WStype_CONNECTED:
      instance_->sendRegister();
      break;
    case WStype_DISCONNECTED:
      instance_->setConnected(false);
      break;
    case WStype_TEXT:
      instance_->handleMessage(payload, length);
      break;
    default:
      break;
  }
}

void LgWebOsSource::setConnected(bool on) {
  if (connected_ == on) return;
  connected_ = on;
  tvMuted_ = -1;
  volume_ = -1;
  if (on && ev_.connected) ev_.connected();
  if (!on && ev_.disconnected) ev_.disconnected();
}

void LgWebOsSource::sendRegister() {
  String msg;
  msg.reserve(strlen(LG_MANIFEST) + 200);
  msg += "{\"id\":\"";
  msg += REGISTER_ID;
  msg += "\",\"type\":\"register\",\"payload\":{\"forcePairing\":false,\"pairingType\":\"PROMPT\",";
  if (clientKey_.length()) {
    msg += "\"client-key\":\"";
    msg += clientKey_;
    msg += "\",";
  }
  msg += "\"manifest\":";
  msg += LG_MANIFEST;
  msg += "}}";
  ws_.sendTXT(msg);
}

void LgWebOsSource::subscribeVolume() {
  String msg = "{\"id\":\"";
  msg += VOLUME_ID;
  msg += "\",\"type\":\"subscribe\",\"uri\":\"ssap://audio/getVolume\"}";
  ws_.sendTXT(msg);
}

void LgWebOsSource::saveKey(const char *key) {
  if (clientKey_ == key) return;
  clientKey_ = key;
  prefs_.putString("client-key", clientKey_);
  logEvent("TV: authorized, key saved");
}

void LgWebOsSource::handleMessage(uint8_t *data, size_t len) {
  JsonDocument doc;
  DeserializationError err = deserializeJson(doc, data, len);
  if (err) {
    logEvent("TV: invalid JSON (%s)", err.c_str());
    return;
  }

  const char *type = doc["type"] | "";
  const char *id = doc["id"] | "";
  JsonObject payload = doc["payload"];

  if (strcmp(id, REGISTER_ID) == 0) {
    if (strcmp(type, "registered") == 0) {
      const char *key = payload["client-key"];
      if (key) saveKey(key);
      setConnected(true);
      subscribeVolume();
    } else if (strcmp(type, "response") == 0 &&
               strcmp(payload["pairingType"] | "", "PROMPT") == 0) {
      logEvent("TV: accept the request on the TV screen");
      if (ev_.prompt) ev_.prompt();
    } else if (strcmp(type, "error") == 0) {
      logEvent("TV: pairing error (%s)", doc["error"] | "unknown");
      // A rejected key is useless: drop it so the next attempt asks again.
      if (clientKey_.length()) {
        clientKey_ = "";
        prefs_.remove("client-key");
      }
    }
    return;
  }

  if (strcmp(id, VOLUME_ID) != 0) return;

  if (strcmp(type, "error") == 0) {
    logEvent("TV: volume subscription error (%s)", doc["error"] | "unknown");
    return;
  }

  // Newer webOS: { volumeStatus: { muteStatus, volume, cause, ... } }
  // Older webOS: { muted, volume, ... }, sometimes without a cause.
  JsonObject status = payload["volumeStatus"];
  JsonVariant muted = status ? status["muteStatus"] : payload["muted"];
  JsonVariant volume = status ? status["volume"] : payload["volume"];

  if (muted.is<bool>()) {
    int8_t now = muted.as<bool>() ? 1 : 0;
    if (now != tvMuted_) {
      tvMuted_ = now;
      if (ev_.muteChanged) ev_.muteChanged(now);
    }
  }

  // Which way the level moved: +1, -1, or 0 (unchanged or first reading).
  int moved = 0;
  if (volume.is<int>()) {
    int level = volume.as<int>();
    if (level != volume_) {
      if (volume_ >= 0) moved = level > volume_ ? 1 : -1;
      volume_ = level;
      if (ev_.volumeLevel) ev_.volumeLevel(level);
    }
  }
  if (!ev_.volumeStep) return;

  // The key that changed the volume. Where it is, and whether it is there at
  // all, depends on the webOS version: without it, follow the level.
  const char *cause = status ? (status["cause"] | (const char *)nullptr) : nullptr;
  if (!cause) cause = payload["cause"] | (const char *)nullptr;
  if (cause && strcmp(cause, "volumeUp") == 0) {
    ev_.volumeStep(true);
  } else if (cause && strcmp(cause, "volumeDown") == 0) {
    ev_.volumeStep(false);
  } else if (moved) {
    if (!causeLogged_) {
      logEvent("TV: volume changes without a key (cause \"%.24s\"), following the level", cause ? cause : "none");
      causeLogged_ = true;
    }
    ev_.volumeStep(moved > 0);
  }
}
