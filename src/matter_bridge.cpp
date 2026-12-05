#include "matter_bridge.h"

#if WITH_MATTER
#include <Matter.h>
#include <platform/DeviceInstanceInfoProvider.h>
#include <platform/PlatformManager.h>
#include <platform/internal/BLEManager.h>

#include <WiFi.h>

#include "amp.h"
#include "state.h"
#include "version.h"

// The library's test credentials report "TEST_VENDOR" / "TEST_PRODUCT", which
// Alexa shows as the description. Report our own names and serial number;
// everything else (IDs, dates, certificates) comes from the original provider.
class BridgeInfo : public chip::DeviceLayer::DeviceInstanceInfoProvider {
 public:
  explicit BridgeInfo(chip::DeviceLayer::DeviceInstanceInfoProvider *base) : base_(base) {}

  CHIP_ERROR GetVendorName(char *buf, size_t size) override { return copy(buf, size, "TV IR Bridge"); }
  CHIP_ERROR GetProductName(char *buf, size_t size) override { return copy(buf, size, "Amplifier IR bridge"); }
  CHIP_ERROR GetProductLabel(char *buf, size_t size) override { return copy(buf, size, "TV IR Bridge " FW_VERSION); }
  CHIP_ERROR GetProductURL(char *buf, size_t size) override {
    return copy(buf, size, "https://github.com/netrace/tv-ir-bridge-esp32");
  }
  CHIP_ERROR GetSerialNumber(char *buf, size_t size) override {
    uint8_t mac[6];
    WiFi.macAddress(mac);
    char serial[13];
    snprintf(serial, sizeof(serial), "%02X%02X%02X%02X%02X%02X", mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);
    return copy(buf, size, serial);
  }

  CHIP_ERROR GetVendorId(uint16_t &id) override { return base_->GetVendorId(id); }
  CHIP_ERROR GetProductId(uint16_t &id) override { return base_->GetProductId(id); }
  CHIP_ERROR GetPartNumber(char *buf, size_t size) override { return base_->GetPartNumber(buf, size); }
  CHIP_ERROR GetManufacturingDate(uint16_t &y, uint8_t &m, uint8_t &d) override {
    return base_->GetManufacturingDate(y, m, d);
  }
  CHIP_ERROR GetHardwareVersion(uint16_t &v) override { return base_->GetHardwareVersion(v); }
  CHIP_ERROR GetHardwareVersionString(char *buf, size_t size) override {
    return base_->GetHardwareVersionString(buf, size);
  }
  CHIP_ERROR GetRotatingDeviceIdUniqueId(chip::MutableByteSpan &span) override {
    return base_->GetRotatingDeviceIdUniqueId(span);
  }

 private:
  static CHIP_ERROR copy(char *buf, size_t size, const char *text) {
    if (strlen(text) + 1 > size) return CHIP_ERROR_BUFFER_TOO_SMALL;
    strcpy(buf, text);
    return CHIP_NO_ERROR;
  }
  chip::DeviceLayer::DeviceInstanceInfoProvider *base_;
};

static MatterOnOffPlugin plug;
static bool lastPaired = false;
static bool bleOff = false;

// Bluetooth is only used to pair with a Matter app. Once paired, stop it: it
// holds tens of KB of the internal RAM that WiFi, TLS and HomeKit need. After
// "Unpair from Matter" the board restarts unpaired, with Bluetooth on again.
static void stopBluetooth() {
  if (bleOff) return;
  bleOff = true;
  chip::DeviceLayer::PlatformMgr().ScheduleWork([](intptr_t) { chip::DeviceLayer::Internal::BLEMgr().Shutdown(); });
  logEvent("Matter: paired, Bluetooth off");
}

// A command from Alexa or another Matter controller. It arrives on the Matter
// task: only record it, matterLoop() applies it from loop(), because ampPower()
// also updates HomeKit, and HomeSpan must only be called from its own task.
static volatile int8_t pendingPower = -1;  // -1 none, 0 off, 1 on

static bool onPlug(bool on) {
  pendingPower = on ? 1 : 0;
  return true;
}

void matterLoop() {
  int8_t p = pendingPower;
  if (p < 0) return;
  pendingPower = -1;
  if (stateGet().ampOn != (p == 1)) ampPower(p == 1, FROM_MATTER);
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
    if (paired && event == MATTER_COMMISSIONING_COMPLETE) stopBluetooth();
  });
  Matter.begin();
  // Basic Information attributes are read from the provider at every read.
  static BridgeInfo info(chip::DeviceLayer::GetDeviceInstanceInfoProvider());
  chip::DeviceLayer::SetDeviceInstanceInfoProvider(&info);
  lastPaired = Matter.isDeviceCommissioned();
  logEvent(lastPaired ? "Matter: started, paired" : "Matter: started, waiting for pairing");
  if (lastPaired) stopBluetooth();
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
