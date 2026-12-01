#pragma once

#include <ArduinoJson.h>

#include "tv_source.h"

// Finds TVs of a given type on the local network, without blocking the main
// loop for the SSDP part: start it, call tvDiscoveryLoop() from loop(), read
// the results from the web interface. A discovery takes about 6 seconds.
//
// Methods, as declared by the TV type:
// * SSDP M-SEARCH for the type's search target; the name comes from the
//   response headers or, failing that, from the UPnP device description;
// * mDNS browse of a service (e.g. AirPlay), keeping the answers whose TXT
//   "manufacturer" record contains the type's manufacturer name.

void tvDiscoveryStart(const TvType &type);
void tvDiscoveryLoop();
void tvDiscoveryJson(JsonObject out);  // {"running":bool,"tvs":[{"ip","name","model","via"}]}
