#pragma once

// WiFi setup portal, used when no WiFi network is configured.
//
// Opens the setup access point (random password, shown on the display with a
// QR code), answers every DNS name with its own address so phones open the
// setup page by themselves (captive portal), lists the networks around, tests
// the chosen network and password, and only then saves them and restarts.
// Replaces HomeSpan's own setup access point.

void portalBegin(const char *apSsid, const char *apPassword);
void portalLoop();
bool portalActive();
