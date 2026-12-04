#pragma once

#include <ArduinoJson.h>

// Firmware updates from the project's GitHub releases.
//
// Once a day (and two minutes after start) the bridge asks GitHub for the
// latest release and compares its tag with FW_VERSION. A newer one is shown in
// the web interface and the event log; it is installed when the user presses
// Install or, in automatic mode, by itself while the TV is off. Downloads go
// over HTTPS with the server certificate checked against the bundled root
// certificates, and only from FW_REPO.

enum UpdateMode : uint8_t { UPDATE_OFF = 0, UPDATE_NOTIFY = 1, UPDATE_AUTO = 2 };

void updaterLoop();
void updaterCheckNow();
void updaterInstallNow();          // install the release found by the last check
void updaterJson(JsonObject out);  // {"latest","available","checking","installing","error","url"}
