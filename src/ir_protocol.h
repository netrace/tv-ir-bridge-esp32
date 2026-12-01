#pragma once

#include <stdint.h>

// Timing of a pulse-distance / pulse-width IR protocol, as described by a
// lircd.conf remote without RC5/RC6/raw encodings: NEC, NECx (Samsung),
// Sony SIRC, Panasonic-style and most amplifier remotes.
//
// One frame = [header] + bits (MSB first) + [trailing pulse]. All times in us.
//
// Optional repeat frame, sent while a key is held (lircd send_repeat):
// [header, with repeatHeader] + repeat pulse + repeat space + [trailing pulse],
// one per frame period. NEC: 9000/2250 + 560. Without one (NECx2, Sony),
// a held key repeats the full command.
//
// New fields go at the end: settings stored by older versions load into the
// beginning of the struct and keep the defaults for the rest.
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
  uint16_t repeatMark = 0;      // 0 = no repeat frame: a held key repeats the full command
  uint16_t repeatSpace = 0;
  bool repeatHeader = false;    // header also before the repeat frame (lircd REPEAT_HEADER)
};

// Cambridge Audio 540R ("CA540Rv2" lircd file): NECx2, 32 bits, 38.4 kHz.
// Its remote repeats the full command while a key is held.
inline IrProtocol cambridge540rProtocol() {
  return IrProtocol();
}
