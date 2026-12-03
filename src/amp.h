#pragma once

#include <Arduino.h>

#include "settings.h"

// Amplifier actions. Every change goes through here, so the IR output,
// the display, the web interface and HomeKit stay consistent.
enum AmpSource : uint8_t { FROM_TV, FROM_HOMEKIT, FROM_WEB, FROM_BUTTON, FROM_MQTT, FROM_GUARD, FROM_MATTER };

void ampBegin();
void ampPower(bool on, AmpSource src);
void ampMute(bool muted, AmpSource src);
void ampVolume(bool up, AmpSource src);  // queued, sent by ampVolumeLoop()
void ampVolumeLoop();            // call from loop(): sends volume frames, never waits
void ampSendRaw(IrCommand cmd);  // test a code without touching the state
void ampApplyIrOutput();         // apply settings.irProtocol / irModulated / irInverted
void ampTvChanged(bool on);      // TV on / off: amplifier on at once, off after a short delay
void ampGuardLoop();             // call from loop(): periodic AMP_OFF while the TV is off

// Implemented in main.cpp: mirror a change into the HomeKit characteristics.
void homekitReflectPower(bool on);
void homekitReflectMute(bool muted);
