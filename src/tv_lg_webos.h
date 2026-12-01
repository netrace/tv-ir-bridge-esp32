#pragma once

#include <Arduino.h>
#include <Preferences.h>
#include <ArduinoJson.h>
#include <WebSocketsClient.h>

#include "tv_source.h"

// LG webOS TVs: secure WebSocket (port 3001), pairing with an on screen
// prompt, then two subscriptions:
// * ssap://audio/getVolume: mute, volume level and the key that changed it;
// * ssap://com.webos.service.tvpower/power/getPowerState: the power state.
//   With Quick Start+ the TV keeps its network on in standby, so the socket
//   stays open or closes late: the power state tells at once that it is off.
//   TVs without the service (older webOS) count as on while connected.
class LgWebOsSource : public TvSource {
 public:
  void begin(const TvConfig &config, const TvEvents &events) override;
  void loop() override;
  bool connected() const override { return connected_; }
  void forgetPairing() override;

 private:
  static void onEvent(WStype_t type, uint8_t *payload, size_t length);
  void handleMessage(uint8_t *data, size_t len);
  void sendRegister();
  void subscribeVolume();
  void subscribePower();
  void handlePower(const char *type, JsonObject payload);
  void setConnected(bool on);
  void saveKey(const char *key);

  static LgWebOsSource *instance_;  // the WebSocket library takes a plain callback
  WebSocketsClient ws_;
  Preferences prefs_;
  TvEvents ev_;
  String clientKey_;
  bool started_ = false;
  bool connected_ = false;      // TV on, as reported to the bridge
  bool registered_ = false;     // socket open and paired
  bool powerKnown_ = false;     // power state received (or not available)
  uint32_t registeredAt_ = 0;
  char lastPower_[64] = "";   // last power state logged
  int8_t tvMuted_ = -1;   // -1 unknown, 0 off, 1 on
  int16_t volume_ = -1;
  bool causeLogged_ = false;  // logged once per boot
};
