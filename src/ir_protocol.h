#pragma once

#include <stdint.h>

// Timing of a pulse-distance / pulse-width IR protocol, as described by a
// lircd.conf remote without RC5/RC6/raw encodings: NEC, NECx (Samsung),
// Sony SIRC, Panasonic-style and most amplifier remotes.
//
// One frame = [header] + bits (MSB first) + [trailing pulse]. All times in us.
struct IrProtocol {
  uint16_t headerMark = 4512;   // 0 = no header
  uint16_t headerSpace = 4512;
  uint16_t oneMark = 564;
  uint16_t oneSpace = 1692;
  uint16_t zeroMark = 564;
  uint16_t zeroSpace = 564;
  uint16_t trailMark = 564;     // 0 = no trailing pulse
  uint8_t bits = 32;            // 1..32
  uint8_t frames = 1;           // frames per command (lircd: 1 + min_repeat)
  bool constLength = true;      // gap is the whole frame period (CONST_LENGTH)
  uint32_t gapUs = 108000;
  uint32_t carrierHz = 38400;   // only used when the output is modulated
};

// Cambridge Audio 540R ("CA540Rv2" lircd file): NECx, 32 bits, 38.4 kHz.
inline IrProtocol cambridge540rProtocol() {
  return IrProtocol();
}
