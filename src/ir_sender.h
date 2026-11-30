#pragma once

#include <Arduino.h>

#include "ir_protocol.h"

// IR sender on the ESP32 RMT peripheral.
//
// Builds the same pulse train as lircd (lib/transmit.c) for space/pulse
// encoded remotes: header, bits MSB first, trailing pulse, then the gap
// (whole frame period with CONST_LENGTH). With the default protocol this is
// exactly what lircd 0.9.4c sent for the Cambridge Audio 540R.
//
// Two output modes:
//   modulated   pulses carry the protocol carrier (50% duty): for an IR LED or
//               an "IR Emitter In" jack, which expect modulated commands.
//   direct      no carrier, the pin is simply high during each pulse: for a
//               wired "Control Bus" input, which expects unmodulated TTL
//               commands. This is what lirc_rpi produced with softcarrier=0.
// "inverted" swaps the levels (idle high, low during pulses).
class IrSender {
 public:
  explicit IrSender(int pin) : pin_(pin) {}

  bool begin() {
    ready_ = rmtInit(pin_, RMT_TX_MODE, RMT_MEM_NUM_BLOCKS_1, 1000000);  // 1 tick = 1 us
    if (ready_) applyOutput();
    return ready_;
  }

  void configure(const IrProtocol &protocol, bool modulated, bool inverted) {
    protocol_ = protocol;
    if (protocol_.bits < 1 || protocol_.bits > 32) protocol_.bits = 32;
    if (protocol_.frames < 1) protocol_.frames = 1;
    if (protocol_.carrierHz == 0) protocol_.carrierHz = 38000;
    modulated_ = modulated;
    inverted_ = inverted;
    if (ready_) applyOutput();
  }

  void send(uint32_t code) {
    if (!ready_) return;
    for (int f = 0; f < protocol_.frames; f++) sendFrame(code);
  }

 private:
  static constexpr uint16_t kMaxDuration = 32767;  // RMT symbol limit (15 bits)

  void sendFrame(uint32_t code) {
    const IrProtocol &p = protocol_;
    // Wait for the gap left by the previous frame.
    uint32_t now = micros();
    if ((int32_t)(nextFrameUs_ - now) > 0) delayMicroseconds(nextFrameUs_ - now);

    rmt_data_t frame[34];
    size_t n = 0;
    uint32_t length = 0;
    if (p.headerMark) frame[n++] = symbol(p.headerMark, p.headerSpace, length);
    for (int bit = p.bits - 1; bit >= 0; bit--) {
      bool one = (code >> bit) & 1;
      frame[n++] = symbol(one ? p.oneMark : p.zeroMark, one ? p.oneSpace : p.zeroSpace, length);
    }
    if (p.trailMark) frame[n++] = symbol(p.trailMark, 100, length);

    uint32_t start = micros();
    rmtWrite(pin_, frame, n, RMT_WAIT_FOR_EVER);
    if (p.constLength && p.gapUs > length) {
      nextFrameUs_ = start + p.gapUs;
    } else {
      nextFrameUs_ = start + length + p.gapUs;
    }
  }

  void applyOutput() {
    rmtSetCarrier(pin_, modulated_, !inverted_, protocol_.carrierHz, 0.5f);
    rmtSetEOT(pin_, inverted_ ? HIGH : LOW);
    // Drive the idle level right away, before the first command.
    rmt_data_t idle;
    idle.level0 = inverted_ ? 1 : 0;
    idle.duration0 = 10;
    idle.level1 = idle.level0;
    idle.duration1 = 10;
    rmtWrite(pin_, &idle, 1, RMT_WAIT_FOR_EVER);
  }

  rmt_data_t symbol(uint32_t markUs, uint32_t spaceUs, uint32_t &length) const {
    rmt_data_t s;
    s.level0 = inverted_ ? 0 : 1;
    s.duration0 = markUs > kMaxDuration ? kMaxDuration : markUs;
    s.level1 = inverted_ ? 1 : 0;
    s.duration1 = spaceUs > kMaxDuration ? kMaxDuration : spaceUs;
    length += s.duration0 + s.duration1;
    return s;
  }

  int pin_;
  bool ready_ = false;
  IrProtocol protocol_;
  bool modulated_ = false;
  bool inverted_ = false;
  uint32_t nextFrameUs_ = 0;
};
