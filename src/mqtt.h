#pragma once

#include <Arduino.h>

// Optional Home Assistant integration over MQTT (disabled by default).
// Publishes discovery configs, state and availability; accepts commands.
void mqttBegin();               // call once the network is up
void mqttLoop();
void mqttRequestPublish();      // state changed: publish soon
void mqttRestart();             // settings changed: reconnect with the new ones
const char *mqttStatusText();   // "disabled", "connected", "disconnected"
