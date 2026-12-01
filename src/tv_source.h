#pragma once

#include <Arduino.h>

// A TV integration. Each implementation watches one kind of TV and reports
// the same normalized events; the rest of the firmware (IR, HomeKit, display,
// Home Assistant, off guard) only ever sees these events.
//
// To add a TV type:
//   1. implement TvSource in src/tv_<type>.cpp
//   2. add it to TV_TYPES in src/tv_source.cpp
// The web interface lists the registered types by itself.

struct TvEvents {
  void (*connected)() = nullptr;           // TV turned on (and ready)
  void (*disconnected)() = nullptr;        // TV turned off or unreachable
  void (*prompt)() = nullptr;              // TV waits for the user to authorize the bridge
  void (*muteChanged)(bool muted) = nullptr;
  void (*volumeLevel)(int level) = nullptr;  // 0..100, when the TV reports it
  void (*volumeStep)(bool up) = nullptr;     // one volume step on the TV
};

// Connection settings shared by network based integrations.
struct TvConfig {
  const char *host;  // IP address or host name, empty = not configured
  uint16_t port;
};

class TvSource {
 public:
  virtual ~TvSource() {}
  virtual void begin(const TvConfig &config, const TvEvents &events) = 0;  // network is up
  virtual void loop() = 0;
  virtual bool connected() const = 0;
  virtual void forgetPairing() {}  // drop stored credentials and pair again
};

struct TvType {
  const char *id;            // stored in the settings, e.g. "lg_webos"
  const char *name;          // shown in the web interface
  uint16_t defaultPort;
  bool hasPairing;           // offers "pair again" in the web interface
  TvSource *(*create)();
  // Network discovery (see tv_discovery.h); nullptr = not supported.
  const char *ssdpTarget;        // SSDP search target
  const char *mdnsService;       // mDNS service to browse over TCP, e.g. "airplay"
  const char *mdnsManufacturer;  // text the TXT "manufacturer" record must contain
};

extern const TvType TV_TYPES[];
extern const size_t TV_TYPE_COUNT;
const TvType *tvTypeFind(const char *id);  // nullptr if unknown

// The active integration, chosen from settings.tvType.
void tvBegin(const TvEvents &events);  // call once the network is up
void tvLoop();
bool tvConfigured();                   // a TV type and address are set
void tvForgetPairing();
