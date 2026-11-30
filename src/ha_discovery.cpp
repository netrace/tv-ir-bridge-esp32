#include "ha_discovery.h"

#include <ArduinoJson.h>
#include <stdio.h>
#include <string.h>

namespace {

struct Entity {
  const char *component;   // "switch", "button", "sensor"
  const char *object;      // object id, unique within the device
  const char *name;
  const char *icon;
  const char *command;     // command topic below the base topic, or nullptr
  const char *valueKey;    // key in the state JSON, or nullptr
  bool diagnostic;
};

const Entity ENTITIES[] = {
    {"switch", "amplifier", "Amplifier", "mdi:amplifier", HA_TOPIC_AMP_SET, "amp", false},
    {"switch", "mute", "Mute", "mdi:volume-off", HA_TOPIC_MUTE_SET, "mute", false},
    {"button", "volume_up", "Volume up", "mdi:volume-plus", HA_TOPIC_VOL_UP, nullptr, false},
    {"button", "volume_down", "Volume down", "mdi:volume-minus", HA_TOPIC_VOL_DOWN, nullptr, false},
    {"sensor", "tv_volume", "TV volume", "mdi:volume-high", nullptr, "volume", false},
    {"sensor", "tv", "TV", "mdi:television", nullptr, "tv", false},
    {"sensor", "rssi", "WiFi signal", nullptr, nullptr, "rssi", true},
};

void topic(char *out, size_t size, const char *base, const char *sub) {
  snprintf(out, size, "%s/%s", base, sub);
}

}  // namespace

void haDiscoveryConfigs(const HaDevice &dev, void (*emit)(const char *, const char *, void *), void *ctx) {
  char availability[96], state[96], buf[96];
  topic(availability, sizeof(availability), dev.baseTopic, HA_TOPIC_AVAILABILITY);
  topic(state, sizeof(state), dev.baseTopic, HA_TOPIC_STATE);

  for (const Entity &e : ENTITIES) {
    JsonDocument doc;
    char uniqueId[80];
    snprintf(uniqueId, sizeof(uniqueId), "%s_%s", dev.id, e.object);
    doc["name"] = e.name;
    doc["unique_id"] = uniqueId;
    if (e.icon) doc["icon"] = e.icon;
    if (e.diagnostic) doc["entity_category"] = "diagnostic";

    JsonArray avail = doc["availability"].to<JsonArray>();
    avail.add<JsonObject>()["topic"] = availability;

    if (e.command) {
      topic(buf, sizeof(buf), dev.baseTopic, e.command);
      doc["command_topic"] = buf;
    }
    if (!strcmp(e.component, "button")) doc["payload_press"] = "PRESS";

    if (e.valueKey) {
      char tpl[64];
      snprintf(tpl, sizeof(tpl), "{{ value_json.%s }}", e.valueKey);
      doc["state_topic"] = state;
      doc["value_template"] = tpl;
    }
    if (!strcmp(e.component, "switch")) {
      doc["payload_on"] = "ON";
      doc["payload_off"] = "OFF";
      doc["state_on"] = "ON";
      doc["state_off"] = "OFF";
    }
    if (!strcmp(e.object, "tv_volume")) {
      doc["state_class"] = "measurement";
      doc["unit_of_measurement"] = "%";
      // Unknown volume (TV off) makes the sensor unavailable instead of 0.
      JsonObject a = avail.add<JsonObject>();
      a["topic"] = state;
      a["value_template"] = "{{ 'online' if value_json.volume is number else 'offline' }}";
      doc["availability_mode"] = "all";
    }
    if (!strcmp(e.object, "tv")) {
      doc["device_class"] = "enum";
      JsonArray options = doc["options"].to<JsonArray>();
      for (const char *o : {"on", "off", "pairing", "not_configured"}) options.add(o);
    }
    if (!strcmp(e.object, "rssi")) {
      doc["device_class"] = "signal_strength";
      doc["unit_of_measurement"] = "dBm";
      doc["state_class"] = "measurement";
    }

    JsonObject device = doc["device"].to<JsonObject>();
    device["identifiers"].to<JsonArray>().add(dev.id);
    device["name"] = dev.name;
    device["manufacturer"] = "DIY";
    device["model"] = "TV IR Bridge (Waveshare ESP32-S3-ePaper-1.54)";
    device["sw_version"] = dev.swVersion;
    if (dev.configUrl && *dev.configUrl) device["configuration_url"] = dev.configUrl;

    char cfgTopic[128];
    snprintf(cfgTopic, sizeof(cfgTopic), "%s/%s/%s/%s/config", dev.prefix, e.component, dev.id, e.object);
    char payload[1024];
    if (measureJson(doc) >= sizeof(payload)) continue;  // never send a truncated config
    serializeJson(doc, payload, sizeof(payload));
    emit(cfgTopic, payload, ctx);
  }
}

size_t haStateJson(char *out, size_t size, bool ampOn, bool muted, const char *tv, int volume, int rssi) {
  JsonDocument doc;
  doc["amp"] = ampOn ? "ON" : "OFF";
  doc["mute"] = muted ? "ON" : "OFF";
  doc["tv"] = tv;
  if (volume >= 0) {
    doc["volume"] = volume;
  } else {
    doc["volume"] = nullptr;
  }
  doc["rssi"] = rssi;
  return serializeJson(doc, out, size);
}
