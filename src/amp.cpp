#include "amp.h"

#include <WiFi.h>

#include "board.h"
#include "ir_sender.h"
#include "state.h"
#include "tv_source.h"

static IrSender ir(IR_PIN);

static const char *const SOURCE_NAMES[] = {"TV", "Casa", "web", "tasto", "Home Assistant", "controllo periodico"};

static uint32_t floodWindowStart = 0;
static uint16_t floodCount = 0;
static uint32_t floodUntil = 0;

static bool send(IrCommand cmd, AmpSource src) {
  if (!settings.hasIr(cmd)) return false;
  ir.send(settings.ir[cmd]);
  logEvent("IR %s da %s", IR_COMMAND_NAMES[cmd], SOURCE_NAMES[src]);
  return true;
}

// Discrete code when the device has one; otherwise the toggle code, but only
// when the tracked state differs from the wanted one.
static void sendDiscreteOrToggle(IrCommand discrete, IrCommand toggle, bool changes, AmpSource src) {
  if (settings.hasIr(discrete)) {
    send(discrete, src);
  } else if (settings.hasIr(toggle)) {
    if (changes) send(toggle, src);
  } else {
    logEvent("Nessun codice IR per %s", IR_COMMAND_NAMES[discrete]);
  }
}

void ampApplyIrOutput() {
  ir.configure(settings.irProtocol, settings.irModulated, settings.irInverted);
}

void ampBegin() {
  ampApplyIrOutput();
  if (!ir.begin()) logEvent("IR: inizializzazione RMT fallita");
}

void ampSendRaw(IrCommand cmd) {
  if (!settings.hasIr(cmd)) return;
  ir.send(settings.ir[cmd]);
  logEvent("IR %s (prova)", IR_COMMAND_NAMES[cmd]);
}

// Off guard state
static bool tvOn = false;
static bool manualHold = false;   // amplifier switched on by hand while the TV is off
static uint32_t guardLast = 0;    // last AMP_OFF (or TV change) time
static bool guardLogged = false;

void ampTvChanged(bool on) {
  tvOn = on;
  manualHold = false;
  guardLast = millis();
  guardLogged = false;
}

void ampGuardLoop() {
  if (!settings.guardEnabled || tvOn || !tvConfigured()) return;
  // Without the network the TV state is unknown: never switch off blindly.
  if (WiFi.status() != WL_CONNECTED) {
    guardLast = millis();
    return;
  }
  if (settings.guardRespectManual && manualHold) return;
  // Repeating a toggle code would switch the amplifier on: discrete code only.
  if (!settings.hasIr(IR_AMP_OFF)) return;
  if (millis() - guardLast < (uint32_t)settings.guardMinutes * 60000UL) return;

  guardLast = millis();
  ir.send(settings.ir[IR_AMP_OFF]);
  if (!guardLogged) {
    logEvent("Controllo periodico: TV spenta, AMP_OFF ripetuto ogni %u min", settings.guardMinutes);
    guardLogged = true;
  }
  if (stateGet().ampOn) {
    stateSetAmp(false);
    homekitReflectPower(false);
  }
}

void ampPower(bool on, AmpSource src) {
  if (on && !tvOn && src != FROM_TV && src != FROM_GUARD) manualHold = true;
  if (!on) manualHold = false;
  bool changes = stateGet().ampOn != on;
  sendDiscreteOrToggle(on ? IR_AMP_ON : IR_AMP_OFF, IR_AMP_TOGGLE, changes, src);
  stateSetAmp(on);
  if (on) stateSetMuted(false);  // amplifiers power up unmuted
  if (src != FROM_HOMEKIT) homekitReflectPower(on);
  if (on) homekitReflectMute(false);
}

void ampMute(bool muted, AmpSource src) {
  bool changes = stateGet().muted != muted;
  sendDiscreteOrToggle(muted ? IR_MUTE_ON : IR_MUTE_OFF, IR_MUTE_TOGGLE, changes, src);
  stateSetMuted(muted);
  if (src != FROM_HOMEKIT) homekitReflectMute(muted);
}

static bool floodAllowed() {
  uint32_t now = millis();
  if ((int32_t)(now - floodUntil) < 0) return false;
  if (now - floodWindowStart >= settings.floodWindowMs) {
    floodWindowStart = now;
    floodCount = 0;
  }
  if (++floodCount > settings.floodMaxEvents) {
    floodUntil = now + settings.floodCooldownMs;
    logEvent("Volume TV ignorato per %u ms (troppi eventi)", settings.floodCooldownMs);
    return false;
  }
  return true;
}

void ampVolume(bool up, AmpSource src) {
  if (src == FROM_TV && !floodAllowed()) return;
  if (!send(up ? IR_VOL_UP : IR_VOL_DOWN, src)) {
    logEvent("Nessun codice IR per %s", up ? "VOL_UP" : "VOL_DOWN");
  }
}
