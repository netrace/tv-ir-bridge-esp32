#pragma once

#include <Arduino.h>

#include "ir_protocol.h"

enum IrCommand : uint8_t {
  IR_AMP_ON,
  IR_AMP_OFF,
  IR_VOL_UP,
  IR_VOL_DOWN,
  IR_MUTE_ON,
  IR_MUTE_OFF,
  IR_AMP_TOGGLE,   // used when the device has no discrete on/off codes
  IR_MUTE_TOGGLE,  // used when the device has no discrete mute on/off codes
  IR_COMMAND_COUNT
};

extern const char *const IR_COMMAND_NAMES[IR_COMMAND_COUNT];  // "AMP_ON", ...
extern const char *const IR_COMMAND_KEYS[IR_COMMAND_COUNT];   // "amp_on", ...

// Persistent configuration, stored in NVS and edited from the web interface.
// WiFi credentials are managed by HomeSpan (its setup access point).
struct Settings {
  String tvType = "lg_webos";     // see TV_TYPES in tv_source.cpp
  String tvHost;                  // empty = TV not configured yet
  uint16_t tvPort = 3001;
  String homekitName = "Cambridge Amp";
  String homekitCode;             // 8 digits, generated on first boot
  String webPassword;             // empty = no login

  // Controlled device
  String deviceName = "Cambridge Audio 540R";
  IrProtocol irProtocol;
  uint32_t ir[IR_COMMAND_COUNT];
  uint16_t irPresent = 0;         // bit i set = ir[i] is defined
  bool irModulated = false;       // false = direct (Control Bus), true = carrier (LED / IR Emitter In)
  bool irInverted = false;        // true = idle high, low during pulses

  bool mqttEnabled = false;       // Home Assistant integration
  String mqttHost;
  uint16_t mqttPort = 1883;
  String mqttUser;
  String mqttPassword;
  String mqttPrefix = "homeassistant";

  // TV volume held: the hold ends this long after the last TV volume event.
  uint16_t volumeReleaseMs = 200;

  uint8_t updateMode = 1;         // 0 off, 1 notify, 2 install automatically (see updater.h)

  // Off guard: while the TV is off, repeat AMP_OFF every guardMinutes.
  bool guardEnabled = true;
  uint16_t guardMinutes = 10;
  bool guardRespectManual = true;  // pause after a manual power on while the TV is off

  void load();
  void save();
  void resetDevice();             // back to the Cambridge Audio 540R
  bool hasIr(IrCommand cmd) const { return irPresent & (1u << cmd); }
  static String randomSetupCode();
  static bool validSetupCode(const String &code);
};

extern Settings settings;
