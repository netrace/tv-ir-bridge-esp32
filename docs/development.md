# Development

This page is for people who want to change the firmware or contribute. To use it, the [README](../README.md) is enough.

## Building

You need [PlatformIO](https://platformio.org/).

```bash
pio run
```

This builds the only environment, `waveshare_epaper_v2`:

| Environment | Board | Partitions |
| --- | --- | --- |
| `waveshare_epaper_v2` | V2: ESP32-S3-PICO-1-N8R8, 8 MB flash, 8 MB PSRAM | `default_8MB.csv`, two 3.2 MB OTA slots |

The platform is pinned to pioarduino `55.03.39` (Arduino ESP32 core 3.3), because HomeSpan does not build on core 4 yet.

Every build produces, in `.pio/build/<environment>/`:

* `firmware.bin`, for updates from the web interface;
* `firmware.factory.bin`, a complete image to flash at address `0x0` (bootloader, partitions and firmware).

## Structure

<p align="center"><img src="structure.svg" width="760" alt="Firmware structure: TV integrations, main.cpp, web.cpp and mqtt.cpp all call amp.cpp, which drives ir_sender.h and updates state.cpp; display.cpp and screens.cpp read the state in their own task; settings.cpp is read by all."></p>

| File | Content |
| --- | --- |
| `src/main.cpp` | startup, HomeKit accessory (HomeSpan), TV events, BOOT button |
| `src/amp.cpp` | every amplifier action goes through here: IR, state, HomeKit, held volume key, off guard |
| `src/ir_sender.h`, `src/ir_protocol.h` | IR sender on the RMT peripheral and protocol description |
| `src/tv_source.h`, `src/tv_source.cpp` | common TV interface and registry of TV types |
| `src/tv_lg_webos.cpp` | LG webOS integration: volume and power state subscriptions |
| `src/tv_discovery.cpp` | finds TVs on the network (SSDP and mDNS), as declared by each TV type |
| `src/lg_manifest.h` | webOS pairing manifest, from the lgtv2 project (MIT) |
| `src/display.cpp` | e-Paper driver and refresh task |
| `src/screens.cpp` | screen layouts, without hardware access |
| `src/web.cpp` | web server, API and access control |
| `web/index.html` | web interface; `tools/build_web.py` compresses the pages in `web/` into headers on every build |
| `src/setup_portal.cpp`, `web/setup.html` | WiFi setup network and page (captive portal), used when no WiFi is configured |
| `src/mqtt.cpp`, `src/ha_discovery.cpp` | Home Assistant integration |
| `src/settings.cpp` | settings stored in NVS |
| `src/state.cpp` | state shared between the parts, event log |
| `src/updater.cpp` | checks the GitHub releases and installs updates over HTTPS |
| `src/matter_bridge.cpp` | Matter on/off plug (Alexa, Google Home) |
| `src/console_log.cpp` | copy of the USB serial output for the web page (`GET /api/console`) |
| `src/board.h` | Waveshare board pins |

Ground rules:

* **One place for actions.** TV, Apple Home, web, button, Home Assistant and the off guard all call the functions in `amp.cpp`, which update IR, state, display, HomeKit and MQTT together.
* **One main loop.** HomeSpan, the TV client, the web server and MQTT run in `loop()`. Only the display has its own FreeRTOS task, because an e-Paper refresh takes 0.3 to 2 seconds; it reads the state with `stateGet()`, which copies it under a lock.
* **No allocations on hot paths**, where possible: the board stays on for months.

## Adding a TV type

The TV is a pluggable integration. The rest of the firmware only receives normalized events.

Every integration implements `TvSource` (`src/tv_source.h`) and reports, through `TvEvents`:

| Event | Meaning |
| --- | --- |
| `connected` | TV on and ready |
| `disconnected` | TV off or unreachable |
| `prompt` | the TV waits for the user to authorize the bridge |
| `muteChanged(bool)` | mute turned on or off |
| `volumeLevel(int)` | volume level from 0 to 100, if the TV reports it |
| `volumeStep(bool)` | one volume step, up (`true`) or down |

To add one:

1. create `src/tv_<type>.h` and `src/tv_<type>.cpp` with a class extending `TvSource`, modelled on `src/tv_lg_webos.cpp`;
2. add a line to `TV_TYPES` in `src/tv_source.cpp`: identifier, name, default port, whether it offers pairing again, function that creates the object, and optionally how to find the TV on the network (SSDP search target, mDNS service and manufacturer). With those set, the "Find TV on the network" button works for the new type too.

The "TV type" menu of the web interface updates by itself.

Requirements for an integration:

* report `disconnected` only once per power off, and `muteChanged` only when the state really changes;
* `loop()` must not block: no long waits, use non blocking clients or short timeouts;
* treat data received from the TV as untrusted: limit sizes and validate before use.

## The IR signal

`IrSender` builds the same sequence as lircd (`lib/transmit.c`) for space or pulse encoded remotes: header, bits most significant first, trailing pulse, then the gap. With `CONST_LENGTH` the gap includes the frame.

For the Cambridge 540R: NECx, 4512/4512 µs header, bit 1 = 564/1692 µs, bit 0 = 564/564 µs, 564 µs trailing pulse, 108 ms frame, 38.4 kHz carrier at 50% when the output is modulated.

The repeat frame follows lircd's `send_repeat`: the header (only with `REPEAT_HEADER`), the repeat pulse and space, the trailing pulse. NEC: 9000/2250 µs, then 560 µs. Remotes without a repeat frame (NECx2, like the Cambridge 540R, and Sony) repeat the full command while a key is held, and so does the bridge.

Frames go out in the background (`rmtWriteAsync`) and each one books the next frame slot. Volume commands are queued by `ampVolume()` and sent by `ampVolumeLoop()` when the slot is free, so the main loop never waits for them. A held TV key becomes: the full command on the first event; from the second event on, one frame per slot until no event has arrived for the release time. The frame is the repeat frame, or the full command for protocols without one. If the output stayed idle for more than a fifth of a frame period (slow TV events), the next frame is a full command anyway, because a receiver releases the key when the repeats stop and then ignores repeat frames.

The `lircd.conf` import runs in the browser (`web/index.html`, functions `parseLircd` and `convert`). It joins `pre_data`, code and `post_data` into a single code of up to 32 bits; with `REVERSE` it reverses each part separately, like lircd; `min_repeat` becomes the number of frames per command; `repeat` and the `REPEAT_HEADER` flag become the repeat frame.

## MQTT topics

`XXXXXX` are the last 6 hex digits of the board MAC address.

| Topic | Content |
| --- | --- |
| `tv-ir-bridge/XXXXXX/status` | `online` / `offline` (last will) |
| `tv-ir-bridge/XXXXXX/state` | JSON: `{"amp":"ON","mute":"OFF","tv":"on","volume":23,"rssi":-58}` |
| `tv-ir-bridge/XXXXXX/amp/set` | `ON` / `OFF` |
| `tv-ir-bridge/XXXXXX/mute/set` | `ON` / `OFF` |
| `tv-ir-bridge/XXXXXX/volume_up/press` | any payload |
| `tv-ir-bridge/XXXXXX/volume_down/press` | any payload |
| `homeassistant/<component>/tv-ir-bridge-XXXXXX/<object>/config` | discovery configs |

The bridge also listens to `homeassistant/status`: when Home Assistant restarts, it publishes configs and state again.

## Web API

All responses are JSON. Requests that change something need the `X-Bridge: 1` header and, once a password is set, HTTP Basic authentication with user `admin`.

| Method and path | Use |
| --- | --- |
| `GET /` | web page (gzip compressed) |
| `GET /api/status` | status, event log |
| `GET /api/settings` | settings (without passwords) |
| `POST /api/settings` | save settings and device |
| `POST /api/ir` | `{"cmd":"vol_up"}`: send a command |
| `POST /api/action` | `{"action":"reboot"}` and similar |
| `POST /api/password` | set the password; before one is set, this is the only allowed change |
| `GET /api/homekit/qr.svg` | Apple Home setup QR code, SVG |
| `GET /api/console` | last 8 KB of the serial output, plain text |
| `POST /update` | firmware upload (multipart) |

## Checking tools

They run on a computer, without a board. They need a PlatformIO build done once, for the libraries in `.pio/libdeps`.

| Tool | What it does | Requirements |
| --- | --- | --- |
| `tools/preview/render.sh` | builds the screen code on the PC and renders the previews, including `docs/display.png` | `g++`, Python with `Pillow` and `qrcode` |
| `tools/ha_discovery_test/check.sh` | generates the Home Assistant payloads and checks JSON, sizes and templates | `g++`, Python with `jinja2` |
| `tools/docs_screenshots/shoot.js` | regenerates the web interface screenshots in `docs/` with example data | Node.js with Playwright |

After changing a screen or the web page, regenerate the images:

```bash
tools/preview/render.sh && cp tools/preview/out/screens.png docs/display.png
```

```bash
node tools/docs_screenshots/shoot.js
```

## Continuous integration

`.github/workflows/build.yml` builds both boards and runs the checks on every push and pull request.

`.github/workflows/release.yml` publishes a release. It checks that the version in `src/version.h` has a section in `CHANGELOG.md` and that its tag does not exist yet, builds the firmware, creates the tag `v<version>` and the release, and attaches `firmware.bin` and `factory.bin`. The release notes are taken from the version's section of `CHANGELOG.md`.

To publish a version, update `FW_VERSION` in `src/version.h` and move the "Unreleased" notes of `CHANGELOG.md` under the new version, then push to `main`. The workflow sees the new version, creates the tag `v<version>` and publishes the release; the bridges in use find it on their next daily check.

Do it in a commit that does not touch `.github/workflows`: GitHub does not let the workflow token create a tag on such a commit.

The release can also be started by hand from **Actions → Release → Run workflow** on `main`, or by creating the tag (from the Releases page or with `git push origin v<version>`).
