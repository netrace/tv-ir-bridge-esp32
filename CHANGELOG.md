# Changelog

The format follows [Keep a Changelog](https://keepachangelog.com/en/1.1.0/) and versions follow [Semantic Versioning](https://semver.org/).

## [Unreleased]

## [0.10.2] - 2026-12-05

### Added

* Watchdog: if the main loop stops for a minute, the bridge restarts by itself instead of staying stuck. After such a restart, or a crash, the event log says which part was running ("Previous restart: watchdog, the bridge was stuck, in TV").

### Fixed

* Commands from Alexa (Matter) were applied on the Matter task and also updated HomeKit from there; HomeSpan must only be called from the main loop. They are now applied from the main loop.
* The firmware download of an update feeds the watchdog.

## [0.10.1] - 2026-12-04

### Changed

* Releases are published automatically when a new version reaches `main`.

### Fixed

* Firmware section: when the latest release is older than the installed firmware, it says so instead of "up to date".

## [0.10.0] - 2026-12-04

### Added

* Firmware updates from GitHub: the bridge checks the latest release once a day and shows it in the web interface and the event log, with an Install button. Optionally it installs updates by itself while the TV is off.
* Matter (experimental): the amplifier power as an on/off plug for Alexa, Google Home and other Matter apps, next to Apple Home. Pairing code and QR code in the web interface. It reports "TV IR Bridge" as vendor instead of the library's test name; the software version shown by the apps stays 0, fixed in the precompiled Matter library.
* WiFi setup screen with a QR code: scanning it with the phone camera joins the setup network directly.
* Own WiFi setup page instead of HomeSpan's: network list with signal strength, show password, and a connection test before saving. No more HomeKit setup code field, and nothing loaded from the Internet.
* Apple Home accessory details: manufacturer, model (the web interface address), serial number and firmware version.
* Find TV on the network: the web interface lists the LG webOS TVs found with SSDP and mDNS (AirPlay), and fills in the IP address with a tap.
* Held volume key: a burst of TV volume events becomes one held key, sent the way the original remote sends it (full command repeated every 108 ms for the Cambridge Audio 540R), instead of a series of separate commands. An optional short repeat frame is part of the device protocol (NEC profile, `lircd.conf` import).
* Apple Home setup QR code in the web interface, shown until the device is paired.
* Serial log in the web interface: the last 8 KB written to the USB serial port, including the Apple Home pairing steps, readable without a cable.

### Changed

* Web interface reorganized, one section per topic with a navigation bar: TV, Amplifier IR, Apple Home, Alexa (Matter), Home Assistant (now its own section, with its own Save), Maintenance and Logs. The Matter pairing code stays visible after pairing.
* Once Matter is paired, Bluetooth is turned off to free internal memory; it comes back after "Unpair from Matter".
* Volume commands no longer block the main loop: IR frames go out in the background.

### Removed

* Support for the Waveshare ESP32-S3-ePaper-1.54 V1 (4 MB flash): HomeKit and Matter together do not fit. Only the V2 (8 MB) is built and released.
* The TV volume event limit, replaced by the held key handling and a "release after" time. Saved devices from 0.9.0 keep working.

### Fixed

* With Matter running, the TLS connection to the TV failed for lack of internal memory, so the TV could not be paired or reached. Large TLS buffers now go to PSRAM. The event log reports free memory and settings space once after start.
* Apple Home could not find the accessory after a WiFi setup from the setup page: the setup access point stayed on after the restart, and with two network interfaces the mDNS multicast left on the wrong one. The bridge now runs in station mode only, and the setup network really closes. The bridge also enables mDNS on WiFi and announces its services on every connection.
* With several access points on the same network (mesh, repeaters) the bridge now joins the one with the strongest signal, not the first one found. A weak link made Apple Home pairing time out.
* The amplifier now switches off as soon as an LG TV is turned off. With Quick Start+ the TV keeps its network on in standby, so the bridge noticed only when the connection dropped, up to a minute later or never. The bridge now reads the TV power state, and logs each state it receives.
* TV off and quickly on again no longer sends AMP_OFF then AMP_ON: the amplifier switches off 5 seconds after the TV, and nothing is sent if the TV comes back on before.
* LG TV volume keys did nothing: the key that changed the volume was never read from the TV message. When a webOS version does not report it, the bridge now follows the level, and says so once per boot in the event log.

* WiFi power saving is now disabled: it added about 100 ms of latency and lost Bonjour packets, which made Apple Home pairing time out.
* No more pin errors in the log when the display starts.

## [0.9.0] - 2026-11-30

First public release. It builds and every part has been checked on a computer, but it has not been tried on a real board yet.

### Added

* LG webOS TV and amplifier sync: power, volume and mute.
* IR sender on the RMT peripheral with the same sequence as lircd 0.9.4c; direct (Control Bus) or modulated output.
* Apple Home accessory of type Television, paired with a QR code shown on the display.
* e-Paper display with setup, pairing and status screens.
* Web interface with status, IR tests, setup, maintenance and firmware update.
* Configurable amplifiers: Cambridge Audio 540R profile, NEC, NECx and Sony profiles, `lircd.conf` import, toggle codes.
* Optional Home Assistant integration over MQTT with discovery.
* Off guard while the TV is off.
* Pluggable TV integrations through the `TvSource` interface.
* Protections: required password, CSRF, DNS rebinding, random setup network password.
* Support for the Waveshare ESP32-S3-ePaper-1.54 V1 and V2 boards.

[Unreleased]: https://github.com/netrace/tv-ir-bridge-esp32/compare/v0.10.2...HEAD
[0.10.2]: https://github.com/netrace/tv-ir-bridge-esp32/compare/v0.10.1...v0.10.2
[0.10.1]: https://github.com/netrace/tv-ir-bridge-esp32/compare/v0.10.0...v0.10.1
[0.10.0]: https://github.com/netrace/tv-ir-bridge-esp32/compare/v0.9.0...v0.10.0
[0.9.0]: https://github.com/netrace/tv-ir-bridge-esp32/releases/tag/v0.9.0
