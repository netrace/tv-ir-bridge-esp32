#pragma once

#include <Arduino.h>

// Keeps the last few kilobytes written to the USB serial port (HomeSpan,
// the core, this firmware) in memory, so the web interface can show them
// without a cable. Useful above all for Apple Home pairing, which HomeSpan
// reports only on the serial port.
//
// How: the USB serial port is a HWCDC object whose write() methods are
// virtual. consoleBegin() points the object to a subclass that adds a copy
// into a ring buffer, then calls the original write().

void consoleBegin();            // call first in setup()
String consoleText();           // oldest to newest, at most CONSOLE_SIZE bytes

static const size_t CONSOLE_SIZE = 8192;
