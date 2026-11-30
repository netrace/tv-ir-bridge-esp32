# Avvisi di terze parti

TV IR Bridge è distribuito con licenza [GPL 3.0 o successiva](LICENSE). Usa le librerie e il codice di terze parti elencati qui sotto, tutti con licenze compatibili.

## Codice incluso nel repository

### lgtv2: manifest di pairing webOS

Il file `src/lg_manifest.h` contiene il manifest di pairing del progetto [lgtv2](https://github.com/hobbyquaker/lgtv2), distribuito con licenza MIT:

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

## Librerie usate in compilazione

Non sono incluse nel repository: PlatformIO le scarica durante la compilazione. Il firmware compilato le contiene.

| Libreria | Versione | Licenza | Progetto |
| --- | --- | --- | --- |
| HomeSpan | 2.1.x | MIT | https://github.com/HomeSpan/HomeSpan |
| WebSockets (arduinoWebSockets) | 2.7.x | LGPL 2.1 | https://github.com/Links2004/arduinoWebSockets |
| ArduinoJson | 7.x | MIT | https://github.com/bblanchon/ArduinoJson |
| GxEPD2 | 1.6.x | GPL 3.0 | https://github.com/ZinggJM/GxEPD2 |
| Adafruit GFX Library | 2.0.x | BSD | https://github.com/adafruit/Adafruit-GFX-Library |
| Adafruit BusIO | 1.17.x | MIT | https://github.com/adafruit/Adafruit_BusIO |
| PubSubClient | 2.8 | MIT | https://github.com/knolleary/pubsubclient |
| Arduino core per ESP32 | 3.3.x | LGPL 2.1 | https://github.com/espressif/arduino-esp32 |
| ESP-IDF (compreso il componente qrcode) | 5.x | Apache 2.0 | https://github.com/espressif/esp-idf |

Chi distribuisce il firmware compilato deve rispettare anche queste licenze: in particolare la GPL 3.0 di GxEPD2, che richiede di rendere disponibile il codice sorgente, cosa già soddisfatta da questo repository.

## Altre fonti

* **Pin e controller del display**: ricavati dagli esempi e dallo schema elettrico pubblicati da Waveshare per la scheda ESP32-S3-ePaper-1.54. Nessun codice Waveshare è incluso.
* **Codici IR del Cambridge Audio 540R**: catturati con IrScrutinizer dal telecomando originale.
* **Sequenza IR**: riprodotta studiando `lib/transmit.c` di [LIRC](https://www.lirc.org/) 0.9.4c (GPL 2.0 o successiva). Nessun codice LIRC è incluso.
* **Font del display**: FreeSans, inclusi in Adafruit GFX Library e derivati dai font GNU FreeFont (GPL 3.0 con eccezione per i font).
