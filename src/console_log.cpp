#include "console_log.h"

#include <freertos/FreeRTOS.h>
#include <memory>

namespace {

char ring[CONSOLE_SIZE];
size_t head = 0;     // next write position
bool wrapped = false;
portMUX_TYPE lock = portMUX_INITIALIZER_UNLOCKED;

void keep(const uint8_t *data, size_t len) {
  portENTER_CRITICAL(&lock);
  for (size_t i = 0; i < len; i++) {
    ring[head++] = (char)data[i];
    if (head == CONSOLE_SIZE) {
      head = 0;
      wrapped = true;
    }
  }
  portEXIT_CRITICAL(&lock);
}

}  // namespace

#if ARDUINO_USB_CDC_ON_BOOT && ARDUINO_USB_MODE
#include <HWCDC.h>

namespace {

// Same layout as HWCDC (no data members): only the virtual table differs.
class TeeCdc : public HWCDC {
 public:
  size_t write(uint8_t c) override {
    keep(&c, 1);
    return HWCDC::write(c);
  }
  size_t write(const uint8_t *buffer, size_t size) override {
    keep(buffer, size);
    return HWCDC::write(buffer, size);
  }
};
static_assert(sizeof(TeeCdc) == sizeof(HWCDC), "TeeCdc must not add data");

}  // namespace

void consoleBegin() {
  static TeeCdc tee;  // HWCDC's constructor does nothing; only its vtable is used
  *reinterpret_cast<void **>(&HWCDCSerial) = *reinterpret_cast<void **>(&tee);
}
#else
void consoleBegin() {}  // other serial setups: nothing is copied
#endif

String consoleText() {
  std::unique_ptr<char[]> copy(new (std::nothrow) char[CONSOLE_SIZE]);
  if (!copy) return String();
  size_t start, len;
  portENTER_CRITICAL(&lock);
  memcpy(copy.get(), ring, CONSOLE_SIZE);
  start = wrapped ? head : 0;
  len = wrapped ? CONSOLE_SIZE : head;
  portEXIT_CRITICAL(&lock);

  String out;
  out.reserve(len + 1);
  for (size_t i = 0; i < len; i++) {
    char c = copy[(start + i) % CONSOLE_SIZE];
    if (c == '\r') continue;
    out += (c == '\n' || c == '\t' || (uint8_t)c >= 32) ? c : '?';
  }
  return out;
}
