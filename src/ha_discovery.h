#pragma once

// Home Assistant MQTT discovery payloads. No hardware or network access, so
// the payloads can also be checked on a PC (tools/ha_discovery_test).

#include <stddef.h>
#include <stdint.h>

struct HaDevice {
  const char *id;            // unique, e.g. "tv-ir-bridge-a1b2c3"
  const char *name;          // device name shown in Home Assistant
  const char *baseTopic;     // e.g. "tv-ir-bridge/a1b2c3"
  const char *prefix;        // discovery prefix, normally "homeassistant"
  const char *swVersion;
  const char *configUrl;     // web interface, e.g. "http://192.168.1.57/"
};

// Topics below the base topic.
#define HA_TOPIC_AVAILABILITY "status"     // "online" / "offline" (last will)
#define HA_TOPIC_STATE "state"             // JSON, see haStateJson()
#define HA_TOPIC_AMP_SET "amp/set"         // "ON" / "OFF"
#define HA_TOPIC_MUTE_SET "mute/set"       // "ON" / "OFF"
#define HA_TOPIC_VOL_UP "volume_up/press"  // any payload
#define HA_TOPIC_VOL_DOWN "volume_down/press"

// Calls emit(topic, payload) once per entity config.
void haDiscoveryConfigs(const HaDevice &dev, void (*emit)(const char *topic, const char *payload, void *ctx),
                        void *ctx);

// State payload: {"amp":"ON","mute":"OFF","tv":"on","volume":23,"rssi":-58}
// tv is one of "on", "off", "pairing", "not_configured"; volume is null when unknown.
size_t haStateJson(char *out, size_t size, bool ampOn, bool muted, const char *tv, int volume, int rssi);
