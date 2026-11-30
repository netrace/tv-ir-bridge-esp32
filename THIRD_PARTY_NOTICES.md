# Third party notices

TV IR Bridge is distributed under the [GPL 3.0 or later](LICENSE). It uses the third party libraries and code listed below, all under compatible licenses.

## Code included in this repository

### lgtv2: webOS pairing manifest

The file `src/lg_manifest.h` contains the pairing manifest of the [lgtv2](https://github.com/hobbyquaker/lgtv2) project, distributed under the MIT license:

```
The MIT License (MIT)

Copyright (c) Sebastian Raff

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.

```

## Libraries used at build time

They are not included in this repository: PlatformIO downloads them during the build. The compiled firmware contains them.

| Library | Version | License | Project |
| --- | --- | --- | --- |
| HomeSpan | 2.1.x | MIT | https://github.com/HomeSpan/HomeSpan |
| WebSockets (arduinoWebSockets) | 2.7.x | LGPL 2.1 | https://github.com/Links2004/arduinoWebSockets |
| ArduinoJson | 7.x | MIT | https://github.com/bblanchon/ArduinoJson |
| GxEPD2 | 1.6.x | GPL 3.0 | https://github.com/ZinggJM/GxEPD2 |
| Adafruit GFX Library | 2.0.x | BSD | https://github.com/adafruit/Adafruit-GFX-Library |
| Adafruit BusIO | 1.17.x | MIT | https://github.com/adafruit/Adafruit_BusIO |
| PubSubClient | 2.8 | MIT | https://github.com/knolleary/pubsubclient |
| Arduino core for ESP32 | 3.3.x | LGPL 2.1 | https://github.com/espressif/arduino-esp32 |
| ESP-IDF (including the qrcode component) | 5.x | Apache 2.0 | https://github.com/espressif/esp-idf |

Anyone distributing the compiled firmware must also comply with these licenses: in particular the GPL 3.0 of GxEPD2, which requires making the source code available, already satisfied by this repository.

## Other sources

* **Display pins and controller**: taken from the examples and schematic published by Waveshare for the ESP32-S3-ePaper-1.54 board. No Waveshare code is included.
* **Cambridge Audio 540R IR codes**: captured with IrScrutinizer from the original remote.
* **IR sequence**: reproduced by studying `lib/transmit.c` of [LIRC](https://www.lirc.org/) 0.9.4c (GPL 2.0 or later). No LIRC code is included.
* **Display fonts**: FreeSans, included in Adafruit GFX Library and derived from the GNU FreeFont fonts (GPL 3.0 with font exception).
