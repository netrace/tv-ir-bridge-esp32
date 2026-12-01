#include "settings.h"

#include <Preferences.h>
#include <stddef.h>
#include <esp_random.h>

Settings settings;

const char *const IR_COMMAND_NAMES[IR_COMMAND_COUNT] = {
    "AMP_ON", "AMP_OFF", "VOL_UP", "VOL_DOWN", "MUTE_ON", "MUTE_OFF", "AMP_TOGGLE", "MUTE_TOGGLE"};
const char *const IR_COMMAND_KEYS[IR_COMMAND_COUNT] = {
    "amp_on", "amp_off", "vol_up", "vol_down", "mute_on", "mute_off", "amp_toggle", "mute_toggle"};

// Cambridge Audio 540R ("CA540Rv2"), NECx 32 bit codes from the original lircd file.
static const uint32_t CAMBRIDGE_IR[IR_COMMAND_COUNT] = {
    0x030302FD, 0x0303827D, 0x0303C03F, 0x0303F807, 0x030342BD, 0x0303C23D, 0x030330CF, 0};
static const uint16_t CAMBRIDGE_PRESENT = 0x7F;  // everything but MUTE_TOGGLE

static Preferences prefs;

// The protocol is stored as a blob. Version 0.9 stored it without the
// repeat frame fields: load what is there and decide the repeat frame.
static const size_t PROTOCOL_V1_SIZE = offsetof(IrProtocol, repeatMark);

static void loadProtocol(size_t len) {
  IrProtocol &p = settings.irProtocol;
  if (len == sizeof(IrProtocol)) {
    prefs.getBytes("ir_proto", &p, sizeof(IrProtocol));
  } else if (len == PROTOCOL_V1_SIZE) {
    p = IrProtocol();
    prefs.getBytes("ir_proto", &p, PROTOCOL_V1_SIZE);
    // Keep the Cambridge repeat frame only for the Cambridge timing.
    IrProtocol cambridge = cambridge540rProtocol();
    if (p.headerMark != cambridge.headerMark || p.oneSpace != cambridge.oneSpace ||
        p.bits != cambridge.bits || p.carrierHz != cambridge.carrierHz)
      p.repeatMark = 0;
  }
}

void Settings::resetDevice() {
  deviceName = "Cambridge Audio 540R";
  irProtocol = cambridge540rProtocol();
  memcpy(ir, CAMBRIDGE_IR, sizeof(ir));
  irPresent = CAMBRIDGE_PRESENT;
}

void Settings::load() {
  resetDevice();
  prefs.begin("bridge", true);
  tvType = prefs.getString("tv_type", "lg_webos");
  tvHost = prefs.getString("tv_host", "");
  tvPort = prefs.getUShort("tv_port", 3001);
  homekitName = prefs.getString("hk_name", "Cambridge Amp");
  homekitCode = prefs.getString("hk_code", "");
  webPassword = prefs.getString("web_pwd", "");

  deviceName = prefs.getString("dev_name", deviceName);
  loadProtocol(prefs.getBytesLength("ir_proto"));
  for (int i = 0; i < IR_COMMAND_COUNT; i++) ir[i] = prefs.getULong(IR_COMMAND_KEYS[i], ir[i]);
  irPresent = prefs.getUShort("ir_present", irPresent);
  irModulated = prefs.getBool("ir_mod", false);
  irInverted = prefs.getBool("ir_inv", false);

  mqttEnabled = prefs.getBool("mq_on", false);
  mqttHost = prefs.getString("mq_host", "");
  mqttPort = prefs.getUShort("mq_port", 1883);
  mqttUser = prefs.getString("mq_user", "");
  mqttPassword = prefs.getString("mq_pwd", "");
  mqttPrefix = prefs.getString("mq_prefix", "homeassistant");

  volumeReleaseMs = prefs.getUShort("vol_rel", 300);
  guardEnabled = prefs.getBool("gd_on", true);
  guardMinutes = prefs.getUShort("gd_min", 10);
  guardRespectManual = prefs.getBool("gd_man", true);
  prefs.end();

  if (!validSetupCode(homekitCode)) {
    homekitCode = randomSetupCode();
    save();
  }
}

void Settings::save() {
  prefs.begin("bridge", false);
  prefs.putString("tv_type", tvType);
  prefs.putString("tv_host", tvHost);
  prefs.putUShort("tv_port", tvPort);
  prefs.putString("hk_name", homekitName);
  prefs.putString("hk_code", homekitCode);
  prefs.putString("web_pwd", webPassword);

  prefs.putString("dev_name", deviceName);
  prefs.putBytes("ir_proto", &irProtocol, sizeof(IrProtocol));
  for (int i = 0; i < IR_COMMAND_COUNT; i++) prefs.putULong(IR_COMMAND_KEYS[i], ir[i]);
  prefs.putUShort("ir_present", irPresent);
  prefs.putBool("ir_mod", irModulated);
  prefs.putBool("ir_inv", irInverted);

  prefs.putBool("mq_on", mqttEnabled);
  prefs.putString("mq_host", mqttHost);
  prefs.putUShort("mq_port", mqttPort);
  prefs.putString("mq_user", mqttUser);
  prefs.putString("mq_pwd", mqttPassword);
  prefs.putString("mq_prefix", mqttPrefix);

  prefs.putUShort("vol_rel", volumeReleaseMs);
  for (const char *old : {"fl_max", "fl_win", "fl_cool"})  // volume event limit of version 0.9
    if (prefs.isKey(old)) prefs.remove(old);
  prefs.putBool("gd_on", guardEnabled);
  prefs.putUShort("gd_min", guardMinutes);
  prefs.putBool("gd_man", guardRespectManual);
  prefs.end();
}

bool Settings::validSetupCode(const String &code) {
  if (code.length() != 8) return false;
  bool allSame = true;
  for (int i = 0; i < 8; i++) {
    if (!isdigit(code[i])) return false;
    if (code[i] != code[0]) allSame = false;
  }
  // HomeKit rejects trivial codes.
  return !allSame && code != "12345678" && code != "87654321";
}

String Settings::randomSetupCode() {
  String code;
  do {
    char buf[9];
    snprintf(buf, sizeof(buf), "%08lu", (unsigned long)(esp_random() % 100000000UL));
    code = buf;
  } while (!validSetupCode(code));
  return code;
}
