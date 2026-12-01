#include "amp.h"

#include <WiFi.h>

#include "board.h"
#include "ir_sender.h"
#include "state.h"
#include "tv_source.h"

static IrSender ir(IR_PIN);

static const char *const SOURCE_NAMES[] = {"TV", "HomeKit", "web", "button", "Home Assistant", "off guard"};

static bool send(IrCommand cmd, AmpSource src) {
  if (!settings.hasIr(cmd)) return false;
  ir.send(settings.ir[cmd]);
  logEvent("IR %s from %s", IR_COMMAND_NAMES[cmd], SOURCE_NAMES[src]);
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
    logEvent("No IR code for %s", IR_COMMAND_NAMES[discrete]);
  }
}

void ampApplyIrOutput() {
  ir.configure(settings.irProtocol, settings.irModulated, settings.irInverted);
}

void ampBegin() {
  ampApplyIrOutput();
  if (!ir.begin()) logEvent("IR: RMT init failed");
}

void ampSendRaw(IrCommand cmd) {
  if (!settings.hasIr(cmd)) return;
  ir.send(settings.ir[cmd]);
  logEvent("IR %s (test)", IR_COMMAND_NAMES[cmd]);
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
    logEvent("Off guard: TV is off, repeating AMP_OFF every %u min", settings.guardMinutes);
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

// ---------------------------------------------------------------------------
// Volume.
//
// The TV reports a held volume key as a stream of separate events. Sending
// one full command per event makes the amplifier step, stop, step: with a
// motorized volume knob it stutters, and commands pile up behind each other.
//
// With a repeat frame (as the original remote sends while a key is held) a
// burst of TV events becomes one long press: the first event sends the full
// command; from the second event on, repeat frames follow at the frame rate
// until no event has arrived for settings.volumeReleaseMs.
//
// Without a repeat frame, events become full commands, sent one per frame
// period from loop() and never more than MAX_PENDING behind; a change of
// direction drops the steps still waiting.
//
// Nothing here waits: ampVolumeLoop() sends a frame when the slot is free.

static const uint8_t MAX_PENDING = 3;

static struct {
  int8_t dir = 0;            // +1 up, -1 down, 0 idle
  uint8_t pending = 0;       // full commands waiting
  uint8_t framesLeft = 0;    // frames still to send for the current command
  bool burst = false;        // TV events arriving
  uint32_t firstEvent = 0, lastEvent = 0;
  uint16_t events = 0, commands = 0, repeats = 0, dropped = 0;
} vol;

static IrCommand volCommand() { return vol.dir > 0 ? IR_VOL_UP : IR_VOL_DOWN; }

static void endBurst() {
  if (vol.burst && vol.events > 1) {
    logEvent("TV volume %s held: %u events in %lu ms, %u commands, %u repeats%s", vol.dir > 0 ? "up" : "down",
             vol.events, (unsigned long)(vol.lastEvent - vol.firstEvent), vol.commands, vol.repeats,
             vol.dropped ? ", some steps dropped" : "");
  }
  vol.burst = false;
}

void ampVolume(bool up, AmpSource src) {
  IrCommand cmd = up ? IR_VOL_UP : IR_VOL_DOWN;
  if (!settings.hasIr(cmd)) {
    logEvent("No IR code for %s", IR_COMMAND_NAMES[cmd]);
    return;
  }
  int8_t dir = up ? 1 : -1;
  if (dir != vol.dir) {
    endBurst();
    vol.pending = 0;
    vol.dir = dir;
  }
  uint32_t now = millis();

  if (src != FROM_TV) {
    if (vol.pending < MAX_PENDING) {
      vol.pending++;
      logEvent("IR %s from %s", IR_COMMAND_NAMES[cmd], SOURCE_NAMES[src]);
    } else {
      logEvent("IR %s from %s dropped: too many waiting", IR_COMMAND_NAMES[cmd], SOURCE_NAMES[src]);
    }
    return;
  }

  if (!vol.burst) {
    vol.burst = true;
    vol.firstEvent = now;
    vol.events = vol.commands = vol.repeats = vol.dropped = 0;
    vol.pending = 1;
    logEvent("IR %s from TV", IR_COMMAND_NAMES[cmd]);
  } else if (!ir.hasRepeat()) {
    if (vol.pending < MAX_PENDING) vol.pending++;
    else vol.dropped++;
  }
  vol.events++;
  vol.lastEvent = now;
}

void ampVolumeLoop() {
  if (!vol.dir) return;
  uint32_t now = millis();
  if (vol.burst && now - vol.lastEvent >= settings.volumeReleaseMs) endBurst();
  if (!ir.canSend()) return;

  if (vol.framesLeft) {  // rest of a multi-frame command
    ir.sendFrame(settings.ir[volCommand()]);
    vol.framesLeft--;
  } else if (vol.pending) {
    vol.pending--;
    ir.sendFrame(settings.ir[volCommand()]);
    vol.framesLeft = ir.framesPerCommand() - 1;
    vol.commands++;
  } else if (vol.burst && vol.events > 1 && ir.hasRepeat()) {
    // A receiver releases the key soon after the repeats stop, and then
    // ignores repeats: after a pause (slow TV events) send a command again.
    // A command too many is one extra step; a lost hold is worse.
    if (ir.idleUs() > ir.periodUs() / 5) {
      ir.sendFrame(settings.ir[volCommand()]);
      vol.commands++;
    } else {
      ir.sendRepeat();
      vol.repeats++;
    }
  } else {
    if (!vol.burst) vol.dir = 0;
  }
}
