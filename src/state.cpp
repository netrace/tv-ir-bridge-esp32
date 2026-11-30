#include "state.h"

#include <stdarg.h>

#include "display.h"
#include "mqtt.h"

static BridgeState current;
static portMUX_TYPE stateLock = portMUX_INITIALIZER_UNLOCKED;

BridgeState stateGet() {
  portENTER_CRITICAL(&stateLock);
  BridgeState copy = current;
  portEXIT_CRITICAL(&stateLock);
  return copy;
}

void stateUpdate(void (*fn)(BridgeState &s, intptr_t arg), intptr_t arg) {
  portENTER_CRITICAL(&stateLock);
  fn(current, arg);
  portEXIT_CRITICAL(&stateLock);
  displayRequestUpdate();
  mqttRequestPublish();
}

void stateSetAmp(bool on) {
  stateUpdate([](BridgeState &s, intptr_t v) { s.ampOn = v; }, on);
}
void stateSetMuted(bool muted) {
  stateUpdate([](BridgeState &s, intptr_t v) { s.muted = v; }, muted);
}
void stateSetTv(bool connected) {
  stateUpdate([](BridgeState &s, intptr_t v) {
    s.tvConnected = v;
    s.tvPairingPrompt = false;
    if (!v) s.tvVolume = -1;
  }, connected);
}
void stateSetTvConfigured(bool configured) {
  stateUpdate([](BridgeState &s, intptr_t v) { s.tvConfigured = v; }, configured);
}
void stateSetTvPrompt(bool prompt) {
  stateUpdate([](BridgeState &s, intptr_t v) { s.tvPairingPrompt = v; }, prompt);
}
void stateSetTvVolume(int volume) {
  stateUpdate([](BridgeState &s, intptr_t v) { s.tvVolume = v; }, volume);
}
void stateSetHomeSpan(uint8_t status) {
  stateUpdate([](BridgeState &s, intptr_t v) { s.homespanStatus = v; }, status);
}
void stateSetPaired(bool paired) {
  stateUpdate([](BridgeState &s, intptr_t v) { s.homekitPaired = v; }, paired);
}

void stateSetNetwork(bool connected, const char *ip, const char *hostname) {
  struct Args {
    bool connected;
    const char *ip;
    const char *hostname;
  } args{connected, ip, hostname};
  stateUpdate([](BridgeState &s, intptr_t p) {
    const Args *a = (const Args *)p;
    s.wifiConnected = a->connected;
    strlcpy(s.ip, a->ip ? a->ip : "", sizeof(s.ip));
    strlcpy(s.hostname, a->hostname ? a->hostname : "", sizeof(s.hostname));
  }, (intptr_t)&args);
}

// ---------------------------------------------------------------------------

static const int LOG_SIZE = 30;
static const int LOG_LINE = 112;
static char logLines[LOG_SIZE][LOG_LINE];  // fixed buffers: no heap churn on a device that runs for months
static int logNext = 0;
static int logCount = 0;
static portMUX_TYPE logLock = portMUX_INITIALIZER_UNLOCKED;

void logEvent(const char *fmt, ...) {
  char msg[96];
  va_list ap;
  va_start(ap, fmt);
  vsnprintf(msg, sizeof(msg), fmt, ap);
  va_end(ap);
  Serial.println(msg);

  uint32_t s = millis() / 1000;
  portENTER_CRITICAL(&logLock);
  snprintf(logLines[logNext], LOG_LINE, "%02lu:%02lu:%02lu %s", (unsigned long)(s / 3600),
           (unsigned long)(s / 60 % 60), (unsigned long)(s % 60), msg);
  logNext = (logNext + 1) % LOG_SIZE;
  if (logCount < LOG_SIZE) logCount++;
  portEXIT_CRITICAL(&logLock);
}

// JSON array of the log lines, oldest first. Escapes quotes, backslashes and
// control characters (text from the TV can contain anything).
String logJson() {
  static char copy[LOG_SIZE][LOG_LINE];
  portENTER_CRITICAL(&logLock);
  int count = logCount, next = logNext;
  memcpy(copy, logLines, sizeof(copy));
  portEXIT_CRITICAL(&logLock);

  String out;
  out.reserve(count * 70 + 2);
  out += '[';
  for (int i = 0; i < count; i++) {
    if (i) out += ',';
    out += '"';
    for (const char *c = copy[(next - count + i + LOG_SIZE) % LOG_SIZE]; *c; c++) {
      uint8_t ch = (uint8_t)*c;
      if (ch == '"' || ch == '\\') {
        out += '\\';
        out += (char)ch;
      } else if (ch < 0x20 || ch == 0x7F) {
        char esc[7];
        snprintf(esc, sizeof(esc), "\\u%04x", ch);
        out += esc;
      } else {
        out += (char)ch;
      }
    }
    out += '"';
  }
  out += ']';
  return out;
}
