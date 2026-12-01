#include "tv_lg_webos.h"

#include <ArduinoJson.h>

#include "lg_manifest.h"
#include "state.h"

LgWebOsSource *LgWebOsSource::instance_ = nullptr;

static const char REGISTER_ID[] = "register_0";
static const char VOLUME_ID[] = "volume_sub";
static const char POWER_ID[] = "power_sub";
static const uint32_t POWER_WAIT_MS = 2000;  // then assume a TV without the service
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
  if (!started_) return;
  ws_.loop();
  if (registered_ && !powerKnown_ && millis() - registeredAt_ > POWER_WAIT_MS) {
    powerKnown_ = true;
    logEvent("TV: no power state, using the connection only");
    setConnected(true);
  }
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
      instance_->registered_ = false;
      instance_->powerKnown_ = false;
      instance_->lastPower_[0] = 0;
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
  // Volume messages are ignored while the TV is off: ask for the current
  // mute state and level now.
  if (on && registered_) {
    String msg = "{\"id\":\"";
    msg += VOLUME_ID;
    msg += "\",\"type\":\"request\",\"uri\":\"ssap://audio/getVolume\"}";
    ws_.sendTXT(msg);
  }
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

void LgWebOsSource::subscribePower() {
  String msg = "{\"id\":\"";
  msg += POWER_ID;
  msg += "\",\"type\":\"subscribe\",\"uri\":\"ssap://com.webos.service.tvpower/power/getPowerState\"}";
  ws_.sendTXT(msg);
}

// state: "Active", "Screen Off" (sound on), "Screen Saver", "Active Standby",
// "Suspend", "Power Off". processing, while it changes: "Request Power Off",
// "Request Suspend", "Prepare Suspend", "Request Active Standby", ...
void LgWebOsSource::handlePower(const char *type, JsonObject payload) {
  if (strcmp(type, "error") == 0 || !(payload["returnValue"] | true)) {
    if (!powerKnown_) {
      powerKnown_ = true;
      logEvent("TV: no power state, using the connection only");
      setConnected(true);
    }
    return;
  }
  const char *state = payload["state"] | "";
  const char *processing = payload["processing"] | "";
  if (!*state && !*processing) return;
  bool off = strcmp(state, "Active Standby") == 0 || strcmp(state, "Suspend") == 0 ||
             strcmp(state, "Power Off") == 0 || strstr(processing, "Power Off") ||
             strstr(processing, "Suspend") || strstr(processing, "Active Standby");
  // Log every new state: it shows what each TV model reports.
  char seen[64];
  snprintf(seen, sizeof(seen), "%.24s%s%.32s", state, *processing ? " / " : "", processing);
  if (strcmp(seen, lastPower_) != 0) {
    strlcpy(lastPower_, seen, sizeof(lastPower_));
    logEvent("TV power: %s", seen);
  }
  powerKnown_ = true;
  setConnected(!off);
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
      registered_ = true;
      powerKnown_ = false;
      registeredAt_ = millis();
      subscribeVolume();
      subscribePower();  // reports on or off, see loop() for TVs without it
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

  if (strcmp(id, POWER_ID) == 0) {
    handlePower(type, payload);
    return;
  }
  if (strcmp(id, VOLUME_ID) != 0 || !connected_) return;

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
