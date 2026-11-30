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
  logEvent(clientKey_.length() ? "TV: chiave di pairing presente" : "TV: pairing necessario");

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
  logEvent("TV: chiave di pairing cancellata");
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
  logEvent("TV: autorizzata, chiave salvata");
}

void LgWebOsSource::handleMessage(uint8_t *data, size_t len) {
  JsonDocument doc;
  DeserializationError err = deserializeJson(doc, data, len);
  if (err) {
    logEvent("TV: JSON non valido (%s)", err.c_str());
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
      logEvent("TV: autorizza l'app sullo schermo della TV");
      if (ev_.prompt) ev_.prompt();
    } else if (strcmp(type, "error") == 0) {
      logEvent("TV: errore di pairing (%s)", doc["error"] | "sconosciuto");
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
    logEvent("TV: errore sottoscrizione volume (%s)", doc["error"] | "sconosciuto");
    return;
  }

  // Newer webOS: { volumeStatus: { muteStatus, volume, cause, ... } }
  // Older webOS: { muted, volume, ... } without a cause, so no volume steps.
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

  if (volume.is<int>()) {
    int level = volume.as<int>();
    if (level != volume_) {
      volume_ = level;
      if (ev_.volumeLevel) ev_.volumeLevel(level);
    }
  }

  const char *cause = status ? status["cause"] : nullptr;
  if (!cause || !ev_.volumeStep) return;
  if (strcmp(cause, "volumeUp") == 0) ev_.volumeStep(true);
  if (strcmp(cause, "volumeDown") == 0) ev_.volumeStep(false);
}
