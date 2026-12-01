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
//
// Frames go out in the background (rmtWriteAsync). Each frame books the next
// frame slot: callers in loop() check canSend() instead of waiting.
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

  bool hasRepeat() const { return protocol_.repeatMark != 0; }
  uint8_t framesPerCommand() const { return protocol_.frames; }

  // True when the previous frame period is over and a new frame can start.
  bool canSend() const { return ready_ && (int32_t)(micros() - nextFrameUs_) >= 0; }

  // How long the output has been free, and the period of the last frame.
  uint32_t idleUs() const {
    int32_t d = micros() - nextFrameUs_;
    return d > 0 ? d : 0;
  }
  uint32_t periodUs() const { return nextFrameUs_ - lastBegin_; }

  // Full command (all its frames). Waits for the frame slots, but returns as
  // soon as the last frame has started: the RMT sends it in the background.
  void send(uint32_t code) {
    if (!ready_) return;
    for (int f = 0; f < protocol_.frames; f++) {
      waitSlot();
      sendFrame(code);
    }
  }

  // One frame of a command, or one repeat frame; call only when canSend().
  void sendFrame(uint32_t code) {
    const IrProtocol &p = protocol_;
    n_ = 0;
    uint32_t length = 0;
    if (p.headerMark) frame_[n_++] = symbol(p.headerMark, p.headerSpace, length);
    for (int bit = p.bits - 1; bit >= 0; bit--) {
      bool one = (code >> bit) & 1;
      frame_[n_++] = symbol(one ? p.oneMark : p.zeroMark, one ? p.oneSpace : p.zeroSpace, length);
    }
    if (p.trailMark) frame_[n_++] = symbol(p.trailMark, 100, length);
    start(length);
  }

  void sendRepeat() {
    const IrProtocol &p = protocol_;
    if (!p.repeatMark) return;
    n_ = 0;
    uint32_t length = 0;
    if (p.repeatHeader && p.headerMark) frame_[n_++] = symbol(p.headerMark, p.headerSpace, length);
    frame_[n_++] = symbol(p.repeatMark, p.repeatSpace, length);
    if (p.trailMark) frame_[n_++] = symbol(p.trailMark, 100, length);
    start(length);
  }

 private:
  static constexpr uint16_t kMaxDuration = 32767;  // RMT symbol limit (15 bits)

  void waitSlot() {
    uint32_t now = micros();
    if ((int32_t)(nextFrameUs_ - now) > 0) delayMicroseconds(nextFrameUs_ - now);
  }

  // Starts the frame in frame_ and books the next slot (lircd: with
  // CONST_LENGTH the gap is the whole frame period, otherwise it follows it).
  void start(uint32_t length) {
    while (!rmtTransmitCompleted(pin_)) delayMicroseconds(50);  // never expected
    uint32_t begin = micros();
    lastBegin_ = begin;
    rmtWriteAsync(pin_, frame_, n_);
    const IrProtocol &p = protocol_;
    if (p.constLength && p.gapUs > length) {
      nextFrameUs_ = begin + p.gapUs;
    } else {
      nextFrameUs_ = begin + length + p.gapUs;
    }
  }

  void applyOutput() {
    while (!rmtTransmitCompleted(pin_)) delayMicroseconds(50);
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
  uint32_t lastBegin_ = 0;
  rmt_data_t frame_[34];  // stays valid while the RMT sends it
  size_t n_ = 0;
};
