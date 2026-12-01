#pragma once

#include <Arduino.h>
#include <Preferences.h>
#include <WebSocketsClient.h>

#include "tv_source.h"

// LG webOS TVs: secure WebSocket (port 3001), pairing with an on screen
// prompt, then a subscription to ssap://audio/getVolume, which pushes mute,
// volume level and the direction of each volume change.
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
  void setConnected(bool on);
  void saveKey(const char *key);

  static LgWebOsSource *instance_;  // the WebSocket library takes a plain callback
  WebSocketsClient ws_;
  Preferences prefs_;
  TvEvents ev_;
  String clientKey_;
  bool started_ = false;
  bool connected_ = false;
  int8_t tvMuted_ = -1;   // -1 unknown, 0 off, 1 on
  int16_t volume_ = -1;
  bool causeLogged_ = false;  // logged once per boot
};
