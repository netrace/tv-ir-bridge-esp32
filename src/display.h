#pragma once

#include <Arduino.h>

// e-Paper user interface. Rendering runs in its own FreeRTOS task, so a
// refresh (0.3 s partial, 2 s full) never delays IR, HomeKit or the TV link.

struct DisplaySetupInfo {
  String qrPayload;   // "X-HM://..." HomeKit setup payload
  String setupCode;   // 8 digits
  String apSsid;      // HomeSpan setup access point
  String apPassword;
};

void displayBegin(const DisplaySetupInfo &info);
void displayRequestUpdate();  // redraw soon (coalesced)
void displayForceFull();      // next redraw uses a full refresh (clears ghosting)
