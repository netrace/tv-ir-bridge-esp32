#pragma once

#ifndef WITH_MATTER
#define WITH_MATTER 0
#endif

#include <Arduino.h>

// Matter (Alexa, Google Home, SmartThings...): the amplifier as an on/off
// plug. Built only where the flash has room for it (WITH_MATTER, V2 board).
//
// The Arduino Matter library uses the Matter test credentials: one fixed
// pairing code for every device, accepted by the common controllers for
// personal use. Once paired, the device stops accepting new pairings.

#if WITH_MATTER
void matterBegin();
void matterLoop();                      // call from loop(): applies commands from Matter
void matterReflectPower(bool on);       // power changed elsewhere
bool matterPaired();
String matterPairingCode();             // manual code, 11 digits
String matterQrPayload();               // "MT:..." for a QR code
void matterUnpair();
#else
inline void matterBegin() {}
inline void matterLoop() {}
inline void matterReflectPower(bool) {}
inline bool matterPaired() { return false; }
inline String matterPairingCode() { return String(); }
inline String matterQrPayload() { return String(); }
inline void matterUnpair() {}
#endif
