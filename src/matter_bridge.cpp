#include "matter_bridge.h"

#if WITH_MATTER
#include <Matter.h>

#include "amp.h"
#include "state.h"

static MatterOnOffPlugin plug;
static bool lastPaired = false;

// A command from Alexa or another Matter controller.
static bool onPlug(bool on) {
  if (stateGet().ampOn != on) ampPower(on, FROM_MATTER);
  return true;
}

void matterBegin() {
  plug.begin(stateGet().ampOn);
  plug.onChange(onPlug);
  Matter.onEvent([](matterEvent_t event, const chip::DeviceLayer::ChipDeviceEvent *) {
    bool paired = Matter.isDeviceCommissioned();
    if (paired != lastPaired) {
      lastPaired = paired;
      logEvent(paired ? "Matter: paired" : "Matter: not paired");
    }
  });
  Matter.begin();
  lastPaired = Matter.isDeviceCommissioned();
  logEvent(lastPaired ? "Matter: started, paired" : "Matter: started, waiting for pairing");
}

void matterReflectPower(bool on) { plug.setOnOff(on); }

bool matterPaired() { return Matter.isDeviceCommissioned(); }

String matterPairingCode() { return Matter.getManualPairingCode(); }

String matterQrPayload() {
  String url = Matter.getOnboardingQRCodeUrl();
  int at = url.indexOf("MT:");
  return at >= 0 ? url.substring(at) : String();
}

void matterUnpair() {
  Matter.decommission();
  logEvent("Matter: pairing erased");
}
#endif
