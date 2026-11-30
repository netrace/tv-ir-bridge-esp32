// Prints the Home Assistant discovery configs and a few state payloads, as
// JSON lines, so they can be checked without a broker. See check.sh.
#include <cstdio>
#include <cstring>

#include "ha_discovery.h"

int main() {
  HaDevice dev{"tv-ir-bridge-a1b2c3", "Cambridge Amp", "tv-ir-bridge/a1b2c3", "homeassistant", "2.1.0",
               "http://192.168.1.57/"};
  haDiscoveryConfigs(dev, [](const char *topic, const char *payload, void *) {
    printf("{\"kind\":\"config\",\"topic\":\"%s\",\"size\":%zu,\"payload\":%s}\n", topic, strlen(payload), payload);
  }, nullptr);
  char buf[200];
  haStateJson(buf, sizeof(buf), true, false, "on", 23, -58);
  printf("{\"kind\":\"state\",\"payload\":%s}\n", buf);
  haStateJson(buf, sizeof(buf), false, false, "off", -1, -61);
  printf("{\"kind\":\"state\",\"payload\":%s}\n", buf);
}
