#pragma once

#include <Arduino.h>

// Snapshot of everything the display and the web interface show.
// Written from the main loop, read by the display task: always go through
// stateGet() / the stateSet helpers, which copy under a lock.
struct BridgeState {
  bool ampOn = false;
  bool muted = false;
  bool tvConnected = false;
  bool tvConfigured = false;     // a TV address is set
  bool tvPairingPrompt = false;  // TV is showing the authorization prompt
  int16_t tvVolume = -1;         // 0..100, -1 unknown
  uint8_t homespanStatus = 0;    // HS_STATUS
  bool homekitPaired = false;
  bool wifiConnected = false;
  char ip[16] = "";
  char hostname[40] = "";
};

BridgeState stateGet();
void stateUpdate(void (*fn)(BridgeState &s, intptr_t arg), intptr_t arg);

// Convenience setters; each one wakes the display task.
void stateSetAmp(bool on);
void stateSetMuted(bool muted);
void stateSetTv(bool connected);
void stateSetTvConfigured(bool configured);
void stateSetTvPrompt(bool prompt);
void stateSetTvVolume(int volume);
void stateSetHomeSpan(uint8_t status);
void stateSetPaired(bool paired);
void stateSetNetwork(bool connected, const char *ip, const char *hostname);

// Event log for the web interface (last entries, newest last).
void logEvent(const char *fmt, ...);
String logJson();
