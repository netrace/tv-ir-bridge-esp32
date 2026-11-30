#include "mqtt.h"

#include <PubSubClient.h>
#include <WiFi.h>

#include "amp.h"
#include "ha_discovery.h"
#include "settings.h"
#include "state.h"
#include "version.h"

static WiFiClient net;
static PubSubClient client(net);

static bool started = false;
static volatile bool publishPending = false;
static uint32_t nextAttempt = 0;
static uint32_t retryDelay = 5000;
static uint32_t lastRssiPublish = 0;

static char deviceId[32];     // "tv-ir-bridge-a1b2c3"
static char baseTopic[48];    // "tv-ir-bridge/a1b2c3"
static char configUrl[40];

// Topics, built once in mqttBegin().
static char tAvailability[64], tState[64], tAmpSet[64], tMuteSet[64], tVolUp[64], tVolDown[64];
static char tHaStatus[72];    // "<prefix>/status", rebuilt on every connection

static void buildTopic(char *out, const char *sub) {
  snprintf(out, 64, "%s/%s", baseTopic, sub);
}

static void publishDiscovery() {
  HaDevice dev;
  dev.id = deviceId;
  dev.name = settings.homekitName.c_str();
  dev.baseTopic = baseTopic;
  dev.prefix = settings.mqttPrefix.c_str();
  dev.swVersion = FW_VERSION;
  snprintf(configUrl, sizeof(configUrl), "http://%s/", WiFi.localIP().toString().c_str());
  dev.configUrl = configUrl;
  haDiscoveryConfigs(dev, [](const char *topic, const char *payload, void *) {
    client.publish(topic, payload, true);
  }, nullptr);
}

static void publishState() {
  BridgeState s = stateGet();
  const char *tv = !s.tvConfigured ? "not_configured"
                   : s.tvConnected ? "on"
                   : s.tvPairingPrompt ? "pairing"
                                       : "off";
  char payload[160];
  haStateJson(payload, sizeof(payload), s.ampOn, s.muted, tv, s.tvVolume, WiFi.RSSI());
  client.publish(tState, payload, true);
  lastRssiPublish = millis();
}

static void onMessage(char *topic, byte *payload, unsigned int length) {
  // Only short commands are expected; anything longer is ignored.
  char p[16];
  if (length >= sizeof(p)) return;
  memcpy(p, payload, length);
  p[length] = 0;

  if (!strcmp(topic, tHaStatus)) {
    // Home Assistant restarted: announce everything again.
    if (!strcmp(p, "online")) {
      publishDiscovery();
      publishState();
    }
  } else if (!strcmp(topic, tAmpSet)) {
    if (!strcmp(p, "ON") || !strcmp(p, "OFF")) ampPower(!strcmp(p, "ON"), FROM_MQTT);
  } else if (!strcmp(topic, tMuteSet)) {
    if (!strcmp(p, "ON") || !strcmp(p, "OFF")) ampMute(!strcmp(p, "ON"), FROM_MQTT);
  } else if (!strcmp(topic, tVolUp)) {
    ampVolume(true, FROM_MQTT);
  } else if (!strcmp(topic, tVolDown)) {
    ampVolume(false, FROM_MQTT);
  }
}

static bool connectNow() {
  client.setServer(settings.mqttHost.c_str(), settings.mqttPort);
  snprintf(tHaStatus, sizeof(tHaStatus), "%s/status", settings.mqttPrefix.c_str());
  bool ok;
  if (settings.mqttUser.length()) {
    ok = client.connect(deviceId, settings.mqttUser.c_str(), settings.mqttPassword.c_str(), tAvailability, 1,
                        true, "offline");
  } else {
    ok = client.connect(deviceId, tAvailability, 1, true, "offline");
  }
  if (!ok) return false;

  client.publish(tAvailability, "online", true);
  for (const char *t : {(const char *)tHaStatus, (const char *)tAmpSet, (const char *)tMuteSet,
                        (const char *)tVolUp, (const char *)tVolDown}) {
    client.subscribe(t);
  }
  publishDiscovery();
  publishState();
  return true;
}

// ---------------------------------------------------------------------------

void mqttBegin() {
  if (started) return;
  started = true;

  uint8_t mac[6];
  WiFi.macAddress(mac);
  snprintf(deviceId, sizeof(deviceId), "tv-ir-bridge-%02x%02x%02x", mac[3], mac[4], mac[5]);
  snprintf(baseTopic, sizeof(baseTopic), "tv-ir-bridge/%02x%02x%02x", mac[3], mac[4], mac[5]);
  buildTopic(tAvailability, HA_TOPIC_AVAILABILITY);
  buildTopic(tState, HA_TOPIC_STATE);
  buildTopic(tAmpSet, HA_TOPIC_AMP_SET);
  buildTopic(tMuteSet, HA_TOPIC_MUTE_SET);
  buildTopic(tVolUp, HA_TOPIC_VOL_UP);
  buildTopic(tVolDown, HA_TOPIC_VOL_DOWN);

  client.setBufferSize(1280);  // discovery configs are about 700 bytes
  client.setKeepAlive(30);
  client.setSocketTimeout(3);
  client.setCallback(onMessage);
}

void mqttRestart() {
  if (client.connected()) {
    client.publish(tAvailability, "offline", true);
    client.disconnect();
  }
  nextAttempt = 0;
  retryDelay = 5000;
}

void mqttLoop() {
  if (!started || !settings.mqttEnabled || settings.mqttHost.isEmpty()) return;
  if (WiFi.status() != WL_CONNECTED) return;

  if (!client.connected()) {
    if ((int32_t)(millis() - nextAttempt) < 0) return;
    if (connectNow()) {
      logEvent("MQTT connected to %s", settings.mqttHost.c_str());
      retryDelay = 5000;
    } else {
      logEvent("MQTT: connection to %s failed (state %d)", settings.mqttHost.c_str(), client.state());
      nextAttempt = millis() + retryDelay;
      retryDelay = min<uint32_t>(retryDelay * 2, 120000);  // back off up to 2 minutes
    }
    return;
  }

  client.loop();
  if (publishPending || millis() - lastRssiPublish > 60000) {
    publishPending = false;
    publishState();
  }
}

void mqttRequestPublish() {
  publishPending = true;
}

const char *mqttStatusText() {
  if (!settings.mqttEnabled || settings.mqttHost.isEmpty()) return "disabled";
  return client.connected() ? "connected" : "disconnected";
}
