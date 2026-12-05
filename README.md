# TV IR Bridge: control your amplifier with the LG TV remote, no HDMI-CEC needed

[![Build](https://github.com/netrace/tv-ir-bridge-esp32/actions/workflows/build.yml/badge.svg)](https://github.com/netrace/tv-ir-bridge-esp32/actions/workflows/build.yml)
[![License: GPL v3](https://img.shields.io/badge/license-GPL%20v3-blue.svg)](LICENSE)
![Platform: ESP32-S3](https://img.shields.io/badge/platform-ESP32--S3-orange.svg)

**Turn on the TV and the amplifier turns on too. Press volume up on the TV remote and the amplifier volume goes up.**

TV IR Bridge is open source firmware for the **Waveshare ESP32-S3-ePaper-1.54** board that keeps an infrared controlled amplifier in sync with your TV: power, volume and mute. It also makes the amplifier controllable from **Apple Home**, **Alexa** and Google Home (**Matter**) and, optionally, **Home Assistant**, and shows its status on a small e-Paper display.

It was built for a Cambridge Audio 540R connected to an LG TV, but the amplifier is configured from the browser (ready made profiles or import from a `lircd.conf` file) and the TV is a pluggable integration.

<p align="center">
  <img src="docs/display.png" width="760" alt="The e-Paper display screens: WiFi setup with QR code, Apple Home pairing with QR code, TV volume, muted, amplifier off">
</p>

> **Project status:** in daily use with a Waveshare V2 board, an LG webOS TV and a Cambridge Audio 540R on its Control Bus input, paired with Apple Home and with Alexa on an Echo Show. The "Checked" column below says how each feature was tested. If you try it with other devices, please share how it went in the [issues](https://github.com/netrace/tv-ir-bridge-esp32/issues).

## The problem it solves

Many good stereo amplifiers and older AV receivers have no HDMI, or no HDMI-CEC / ARC. You connect the TV with an optical (Toslink) or analog cable and then:

* the TV remote does not change the amplifier volume, because the optical output has a fixed level;
* the amplifier does not turn on and off with the TV;
* you end up with two remotes, or a universal remote that has to be pointed at both.

TV IR Bridge fixes this without replacing anything. It listens to the TV over WiFi and sends the amplifier the same infrared commands as its own remote: **turn on the TV and the amplifier turns on; press volume or mute on the TV remote and the amplifier follows**. It works with the TV's own remote, including the LG Magic Remote, and with every app that changes the TV volume.

It fits amplifiers with an infrared remote using NEC, NECx or Sony codes, which covers most brands (Cambridge Audio, NAD, Marantz, Denon, Yamaha, Rotel and many others): codes are ready for the Cambridge Audio 540R, and for other models they can be imported from a `lircd.conf` file or typed in.

## Contents

* [The problem it solves](#the-problem-it-solves)
* [How it works](#how-it-works)
* [What's in and what's not](#whats-in-and-whats-not)
* [What you need](#what-you-need)
* [Wiring](#wiring)
* [Installation](#installation)
* [First start](#first-start)
* [Web interface](#web-interface)
* [Apple Home](#apple-home)
* [Alexa and Google Home](#alexa-and-google-home)
* [Home Assistant](#home-assistant)
* [Other amplifiers](#other-amplifiers)
* [Off guard](#off-guard)
* [Security](#security)
* [FAQ](#faq)
* [Contributing](#contributing)
* [License](#license)

## How it works

<p align="center"><img src="docs/overview.svg" width="760" alt="How it works: the LG webOS TV sends power, volume and mute events over WiFi to TV IR Bridge (ESP32-S3 with e-Paper display), which sends the IR signal to the amplifier over a cable or an LED. Apple Home talks to the bridge over HomeKit, Home Assistant over MQTT (optional), the web browser over HTTP."></p>

The bridge connects to the TV over WiFi and listens to its events. When the TV turns on or off, changes volume or mutes, the bridge sends the matching command to the amplifier: over a cable plugged into its control input, or with an infrared LED.

## What's in and what's not

### Features

| Feature | Checked |
| --- | --- |
| TV on and off → amplifier on and off | real hardware |
| TV volume up, down and mute → amplifier, held volume key | real hardware |
| IR signal identical to lircd 0.9.4c | on a PC: pulse train compared |
| Direct output (Control Bus, no carrier) or modulated (LED, IR Emitter In) | on a PC |
| Apple Home: power, plus volume and mute from the Control Center Remote | real hardware |
| Alexa and Google Home through Matter: power | real hardware (Alexa, Echo Show) |
| Apple Home and Matter pairing with QR codes on the display and in the web interface | real hardware |
| e-Paper display with 12 screens | on a PC: previews rendered from the code |
| Web interface, phone friendly, light and dark theme | browser, with simulated data |
| Configurable amplifiers: profiles, `lircd.conf` import, toggle codes | browser, with real and test lircd files |
| Home Assistant over MQTT with discovery | on a PC: payloads and templates checked |
| Off guard while the TV is off | build only |
| Firmware update from the browser | real hardware |
| Update check against the GitHub releases, install with a button or automatically | real hardware (check); install: build only |
| Password, CSRF and DNS rebinding protection | browser (page side) |

### Not supported

| Not supported | Notes |
| --- | --- |
| TVs other than LG webOS | the structure is ready: see [Development](docs/development.md#adding-a-tv-type) |
| RC5, RC6 or raw IR remotes | only space or pulse encoded protocols up to 32 bits (NEC, NECx, Sony and similar) |
| Absolute volume on the amplifier | the amplifier only receives up and down steps |
| Real amplifier state | IR is one way: the bridge cannot tell if someone uses the original remote |
| Access from the Internet, HTTPS | designed for the home network |
| Other boards | only Waveshare ESP32-S3-ePaper-1.54 V2. The V1 (4 MB flash) is no longer supported: HomeKit and Matter do not fit |

### Ideas for the future

* **HDMI CEC**: a TV integration that works with almost every brand
* **IR receiver**: learn the volume keys of any TV remote
* Sony Bravia, Samsung and Philips integrations
* translations of the web interface and display

## What you need

| Part | Notes |
| --- | --- |
| [Waveshare ESP32-S3-ePaper-1.54](https://www.waveshare.com/esp32-s3-epaper-1.54.htm), black and white | not the "G" color version, which takes 20 seconds to refresh. **V2** only (8 MB flash, "V2" printed on the board) |
| RCA cable | an old one to cut, or an RCA plug |
| 1 kΩ resistor | protects the board pin |
| USB C power supply | the board stays always on |
| LG webOS TV | with "LG Connect Apps" enabled in the network settings |

## Wiring

<p align="center"><img src="docs/wiring.svg" width="760" alt="Diagram: header pin 1 (GPIO1) through a 1 kΩ resistor to the RCA centre; pin 6 (GND) to the shield; RCA into the Control Bus In of the Cambridge 540R"></p>

The Cambridge 540R has a **Control Bus** input on the back: an RCA socket that takes remote control commands as an **unmodulated** electrical signal (TTL level). The signal comes straight from a board pin: no LED or transistor is needed.

| 2×6 header pin | Signal | Goes to |
| --- | --- | --- |
| 1 | GPIO1 | RCA centre, through the 1 kΩ resistor |
| 6 | GND | RCA shield (outer contact) |

In the web interface, Device section, the output must be **"Direct (Control Bus)"**, which is the default.

<details>
<summary>Alternatives: IR Emitter In jack or infrared LED</summary>

* **IR Emitter In jack**: takes **modulated** commands. Same wiring, output "Modulated".
* **Infrared LED**: output "Modulated", LED driven by an NPN transistor (`2N2222` or `BC547`). GPIO1 to the base through 1 kΩ, emitter to GND (pin 6), collector to the LED cathode, LED anode to VSYS (pin 2) through a 47 to 100 Ω resistor. Do not connect the LED directly to the pin.

If the amplifier does not respond, try the "Inverted" polarity: some inputs expect the signal high when idle and low during pulses.
</details>

<details>
<summary>Why only lircd 0.9.4c worked on the Raspberry Pi</summary>

This project started as a Node.js bridge on a Raspberry Pi with `lircd`, which only worked with version 0.9.4c. The lircd code that builds the pulses (`lib/transmit.c`) is identical in 0.9.4c and 0.10.1. The difference was most likely the driver: the old `lirc_rpi` module could output the signal without a carrier (`softcarrier=0`), while `gpio-ir-tx` modulates it at 38.4 kHz, which the Control Bus does not expect.

This firmware reproduces the same sequence as lircd 0.9.4c: NECx, 4512/4512 µs header, 32 bits most significant first, 564 µs trailing pulse, 108 ms frame. It is generated by the ESP32 RMT peripheral, so WiFi activity cannot disturb it.
</details>

## Installation

### From the browser, nothing to install

1. Download `tv-ir-bridge-v2-factory.bin` from the latest [release](https://github.com/netrace/tv-ir-bridge-esp32/releases).
2. Connect the board to the computer with a USB C cable.
3. Open Espressif's web flasher, [ESP Tool](https://espressif.github.io/esptool-js/), in Chrome or Edge, and press "Connect".
4. Address `0x0`, choose the `factory.bin` file and press "Program". The first time, press "Erase Flash" first.

### With PlatformIO

You need [PlatformIO](https://platformio.org/), on the command line or as a VS Code extension.

```bash
pio run -e waveshare_epaper_v2 -t upload
```

There is no configuration file to edit: everything is set up from the display and the browser.

### Later updates

From version 0.10.0 the bridge checks the [releases](https://github.com/netrace/tv-ir-bridge-esp32/releases) once a day. A new version shows up at the top of the web interface and in the event log; install it from **Maintenance → Firmware → Install update**. In the same place you can choose to install updates automatically while the TV is off, or not to check at all. Settings and pairings are kept.

You can also upload a `firmware.bin` file by hand, from **Maintenance → Install a file**.

With a cable, flash only `firmware.bin` at address `0x10000` and erase the boot selection at `0xe000`, so the board starts the new firmware even after an update from the web interface. WiFi, password, pairings and settings are kept.

```bash
esptool --chip esp32s3 erase-region 0xe000 0x2000
esptool --chip esp32s3 write-flash 0x10000 tv-ir-bridge-v2-firmware.bin
```

Do not use the `factory.bin` file for updates: it rewrites the whole flash, settings included, and the board starts again from the WiFi setup.

## First start

1. **WiFi.** The display shows a QR code: scan it with the phone camera to join the `TV-IR-Bridge` setup network (the network name and its random password are also written below the code). The setup page opens by itself (otherwise go to `192.168.4.1`): pick your network and enter its password. The bridge tests the connection before saving, so a wrong password is reported right away.
2. **Apple Home.** After the restart the display shows a QR code. In the Home app choose "Add Accessory" and scan it. Home will warn that the accessory is not certified: that is expected.
3. **Password.** Open `http://tv-ir-bridge.local`, or the address shown on the display, and set a password. Until you do, no setting can be changed.
4. **TV.** Turn the TV on, press **Find TV on the network** in the settings and tap your TV (or type its IP address), then save. Accept the authorization request on the TV screen.

Give the TV a fixed IP address, with a DHCP reservation on your router.

## Web interface

<p align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="docs/web-status-dark.png">
    <img src="docs/web-status.png" width="400" alt="Web interface: status of amplifier, TV, TV volume, Apple Home, Alexa (Matter) and Home Assistant, with the IR command buttons">
  </picture>
</p>

| TV | Amplifier IR | Integrations |
| --- | --- | --- |
| <img src="docs/web-settings.png" width="260" alt="TV section: TV type, address, find on the network, held volume key and off guard"> | <img src="docs/web-device.png" width="260" alt="Amplifier IR section during a lircd import: each function mapped to a key of the remote"> | <img src="docs/web-integrations.png" width="260" alt="Apple Home, Alexa (Matter) and Home Assistant sections"> |

The interface, at `http://tv-ir-bridge.local`, has one section per topic, reachable from the bar at the top:

* **Status**: amplifier, TV and integrations at a glance, and a button for every IR command;
* **TV**: type and address (or find it on the network), held volume key, off guard, pair the TV again;
* **Amplifier IR**: profile, `lircd.conf` import, codes, protocol, output type;
* **Apple Home**: setup code and QR code, accessory name, unpair;
* **Alexa (Matter)**: pairing code and QR code, unpair;
* **Home Assistant**: MQTT broker and discovery;
* **Maintenance**: restart, change WiFi, factory reset, firmware update, password;
* **Logs**: events and the serial port output.

**BOOT button** on the board: a short press turns the amplifier on or off. Holding it for 10 seconds erases WiFi and the web password and opens the setup network again.

## Apple Home

The amplifier shows up in the Home app as a **Television**:

* power on and off from the Home app, Siri and automations;
* volume and mute from the **Remote** in Control Center, including the iPhone volume buttons;
* when the TV changes power or mute, Home updates by itself.

Home warns that the accessory is not certified: every do it yourself HomeKit accessory gets that warning, because certification is reserved to manufacturers in Apple's MFi program. Choose "Add Anyway".

HomeKit has no place for a link, so the address of the web interface is shown in the accessory details, as its **Model** (`http://tv-ir-bridge.local`).

## Alexa and Google Home

Through **Matter**, the amplifier shows up in Alexa, Google Home and other Matter apps as a **plug**: "Alexa, turn on the amplifier". It works next to Apple Home.

* Pair it from the Alexa app: Devices, +, Add Device, Matter, then scan the QR code or type the code shown in the **Alexa (Matter)** section of the web interface.
* Volume and mute are not available through Matter: Alexa does not support the Matter speaker type. For volume, Alexa routines can use the IR commands through Home Assistant.
* The firmware uses the Matter test credentials of the Arduino library: fine for personal use, and Alexa accepts them, but the pairing code is the same for every board until it is paired. Once paired, Bluetooth is turned off and no new pairing is accepted until "Unpair from Matter".

## Home Assistant

Optional and disabled by default. You need an MQTT broker, usually the **Mosquitto broker** add-on with the **MQTT** integration.

1. In the bridge web interface, Home Assistant (MQTT) section: enable the integration and enter the broker address, user and password.
2. A new device shows up in Home Assistant, with no YAML to write.

| Entity | Type | Notes |
| --- | --- | --- |
| Amplifier | switch | power on and off |
| Mute | switch | |
| Volume up, Volume down | buttons | one volume step |
| TV volume | sensor | 0 to 100, "unavailable" while the TV is off |
| TV | sensor | `on`, `off`, `pairing`, `not_configured` |
| WiFi signal | diagnostic sensor | dBm |

Apple Home and Home Assistant work at the same time. The MQTT topics are listed in [Development](docs/development.md#mqtt-topics).

## Other amplifiers

In the **Device** section of the web interface:

* **Cambridge Audio 540R profile**, complete;
* **protocol profiles** for NEC, NECx (Samsung) and Sony SIRC 12, 15 and 20 bits, with standard timings and codes to fill in;
* **`lircd.conf` import**: paste your remote's file, for example from the [LIRC remotes database](https://lirc-remotes.sourceforge.net/remotes-table.html). The page reads timings and codes and recognizes the most common keys by itself. It handles `pre_data`, `post_data`, `REVERSE`, `CONST_LENGTH`, `min_repeat` and the `repeat` frame;
* **codes by hand**, in hexadecimal as in lircd files.

Many devices have a single key for power, or for mute. In that case use the **toggle** code: the bridge sends it only when the state really has to change.

## Holding the TV volume key

The TV reports a held volume key as a stream of separate events. Sending one full command per event makes the amplifier step, stop and step again, and commands pile up.

The bridge turns a burst of TV events into one held key, sent the way the device's own remote sends it: the full command, then one frame every 108 ms until the TV events stop for 200 ms (configurable). That frame is the full command again for remotes that repeat it while held (NECx2, like the Cambridge Audio remotes, and Sony), or the short **repeat frame** for remotes that have one (NEC). The repeat frame is part of the device protocol.

A single press stays a single command, and a change of direction stops the held key at once.

After each hold the event log shows how many events the TV sent and over how long: useful to tune the release time.

## Off guard

While the TV is off, the bridge repeats `AMP_OFF` at regular intervals: every 10 minutes by default, configurable from 1 to 240. It fixes a lost command or a power on from the original remote.

So that it never switches the amplifier off when it should not:

* it only works with a dedicated `AMP_OFF` code, because repeating a toggle would switch the device on;
* it only works while WiFi is connected, because without the network the bridge cannot tell whether the TV is on;
* if you power the amplifier on by hand while the TV is off (from Apple Home, the web, the button or Home Assistant), it pauses until the TV turns on again. This exception can be turned off.

## Security

* **Password required** before any change (user `admin`). It can only be reset with the BOOT button, so physical access is needed.
* **CSRF protection**: a page on another site cannot control the bridge, not even with the password saved in the browser.
* **DNS rebinding protection**: the bridge only answers requests addressed to itself.
* **Setup network** with a random password on every boot, shown only on the display.

The bridge is meant for a home network: the interface uses plain HTTP and **must not be exposed to the Internet**. Known limits, and how to report a vulnerability, are in [SECURITY.md](SECURITY.md).

## FAQ

<details>
<summary>Can I control my amplifier volume with the LG TV remote without HDMI-CEC?</summary>

Yes, that is what this project does. The TV tells the bridge over WiFi that its volume changed, and the bridge sends the volume up or down infrared command to the amplifier. The amplifier can be connected to the TV with an optical or analog cable; HDMI is not needed.
</details>

<details>
<summary>Can the amplifier turn on and off with the TV when it is connected by optical cable?</summary>

Yes. The bridge sees the TV power state (also in Quick Start+ standby) and sends the amplifier power commands. If the TV is turned off and quickly on again, nothing is sent, and an optional off guard repeats the off command while the TV stays off.
</details>

<details>
<summary>Does it work with my amplifier?</summary>

If your amplifier has an infrared remote using NEC, NECx or Sony codes (most brands do) and you can find its codes, usually as a `lircd.conf` file in the [LIRC remotes database](https://lirc-remotes.sourceforge.net/remotes-table.html), yes. The bridge drives it through a wired control input or an infrared LED. RC5, RC6 and raw code remotes are not supported yet.
</details>

<details>
<summary>Does it work with Samsung, Sony or Philips TVs?</summary>

Not yet: only LG webOS TVs are supported. The TV is a pluggable integration, see [Development](docs/development.md#adding-a-tv-type).
</details>

<details>
<summary>The amplifier does not respond</summary>

1. In the web interface press "Power on" among the IR commands and look at the event log: `IR AMP_ON from web` must appear.
2. Check the wiring: pin 1 to the RCA centre through the resistor, pin 6 to the shield.
3. In the Device section try the "Inverted" polarity, then the "Modulated" output.
4. With the modulated output and an LED, point a phone camera at the LED: it must flash.
</details>

<details>
<summary>The TV does not connect</summary>

* Check the TV IP address in the settings.
* On the TV enable "LG Connect Apps" (or "Mobile TV On") in the network settings.
* On the first connection the TV asks you to authorize the bridge: if you missed it, use "Pair the TV again" in Maintenance.
</details>

<details>
<summary>I forgot the web interface password</summary>

Hold the BOOT button for 10 seconds: WiFi and password are erased and the board opens the setup network again. The Apple Home and TV pairings are kept.
</details>

<details>
<summary>The display image is upside down</summary>

Change `EPD_ROTATION` in `src/board.h` and rebuild.
</details>

<details>
<summary>Can I use it with another TV?</summary>

Today only with LG webOS TVs. The TV is a pluggable integration, though: adding one means writing a class and registering it. See [Development](docs/development.md#adding-a-tv-type).
</details>

## Contributing

Reports and contributions are welcome: read [CONTRIBUTING.md](CONTRIBUTING.md). Code structure, checking tools and how to add a TV are in [docs/development.md](docs/development.md).

## Credits

Developed with the help of [Claude Code](https://claude.com/claude-code).

## License

[GNU General Public License v3.0 or later](LICENSE). Third party libraries and code, with their licenses, are listed in [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).

This project is not affiliated with or endorsed by LG Electronics, Cambridge Audio, Apple, Home Assistant or Waveshare. Names and trademarks belong to their respective owners. The HomeKit accessory is not certified by Apple and is intended for personal, non commercial use.
