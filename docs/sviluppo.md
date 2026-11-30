# Sviluppo

Questa pagina è per chi vuole modificare il firmware o contribuire. Per usarlo basta il [README](../README.md).

## Compilare

Serve [PlatformIO](https://platformio.org/).

```bash
pio run
```

Compila l'ambiente predefinito, `waveshare_epaper_v2`. Gli ambienti disponibili sono:

| Ambiente | Scheda | Partizioni |
| --- | --- | --- |
| `waveshare_epaper_v2` | V2: ESP32-S3-PICO-1-N8R8, 8 MB flash, 8 MB PSRAM | `default_8MB.csv`, due slot OTA da 3,2 MB |
| `waveshare_epaper_v1` | V1: ESP32-S3FH4R2, 4 MB flash, 2 MB PSRAM | `partitions_4mb_ota.csv`, due slot OTA da 1,9 MB |

La piattaforma è fissata a pioarduino `55.03.39` (core Arduino ESP32 3.3), perché HomeSpan non compila ancora con il core 4. Sulla V1 il firmware occupa circa il 94% dello slot: le aggiunte importanti vanno pensate prima per la V2.

Ogni compilazione produce in `.pio/build/<ambiente>/`:

* `firmware.bin`, per l'aggiornamento dall'interfaccia web;
* `firmware.factory.bin`, immagine completa da caricare all'indirizzo `0x0` (bootloader, partizioni e firmware).

## Struttura

```mermaid
flowchart TB
    subgraph TV["Integrazioni TV"]
        LG["tv_lg_webos.cpp"]
    end
    LG -- "TvEvents" --> MAIN["main.cpp<br/>avvio, HomeKit, tasto"]
    MAIN --> AMP["amp.cpp<br/>azioni amplificatore,<br/>limite volume, spegnimento di sicurezza"]
    AMP --> IR["ir_sender.h<br/>RMT, diretto o modulato"]
    AMP --> STATE["state.cpp<br/>stato condiviso, registro"]
    STATE --> DISP["display.cpp + screens.cpp<br/>e-ink, task separato"]
    STATE --> MQTT["mqtt.cpp + ha_discovery.cpp<br/>Home Assistant"]
    WEB["web.cpp + web/index.html<br/>interfaccia e API"] --> AMP
    MQTT --> AMP
    MAIN --> SET["settings.cpp<br/>NVS"]
```

| File | Contenuto |
| --- | --- |
| `src/main.cpp` | avvio, accessorio HomeKit (HomeSpan), eventi della TV, tasto BOOT |
| `src/amp.cpp` | ogni azione sull'amplificatore passa da qui: IR, stato, HomeKit, limite eventi volume, spegnimento di sicurezza |
| `src/ir_sender.h`, `src/ir_protocol.h` | trasmettitore IR sulla periferica RMT e descrizione del protocollo |
| `src/tv_source.h`, `src/tv_source.cpp` | interfaccia comune delle TV e registro dei tipi |
| `src/tv_lg_webos.cpp` | integrazione LG webOS |
| `src/lg_manifest.h` | manifest di pairing webOS, dal progetto lgtv2 (MIT) |
| `src/display.cpp` | driver e-ink e task di aggiornamento |
| `src/screens.cpp` | disegno delle schermate, senza accesso all'hardware |
| `src/web.cpp` | server web, API e controlli di accesso |
| `web/index.html` | pagina web; `tools/build_web.py` la comprime in `src/web_page.h` a ogni compilazione |
| `src/mqtt.cpp`, `src/ha_discovery.cpp` | integrazione Home Assistant |
| `src/settings.cpp` | impostazioni salvate in NVS |
| `src/state.cpp` | stato condiviso tra le parti e registro eventi |
| `src/board.h` | pin della scheda Waveshare |

Regole di fondo:

* **Un solo punto per le azioni.** TV, Casa, web, tasto, Home Assistant e spegnimento di sicurezza chiamano le funzioni di `amp.cpp`, che aggiornano IR, stato, display, HomeKit e MQTT insieme.
* **Un solo ciclo principale.** HomeSpan, client TV, server web e MQTT girano nel `loop()`. Solo il display ha un task FreeRTOS suo, perché un aggiornamento dell'e-ink dura da 0,3 a 2 secondi; legge lo stato tramite `stateGet()`, che copia sotto lock.
* **Niente allocazioni nei percorsi frequenti**, dove possibile: la scheda resta accesa per mesi.

## Aggiungere un tipo di TV

La TV è un'integrazione intercambiabile. Il resto del firmware riceve solo eventi normalizzati.

Ogni integrazione implementa `TvSource` (`src/tv_source.h`) e segnala, tramite `TvEvents`:

| Evento | Significato |
| --- | --- |
| `connected` | TV accesa e pronta |
| `disconnected` | TV spenta o non raggiungibile |
| `prompt` | la TV aspetta che l'utente autorizzi il bridge |
| `muteChanged(bool)` | muto attivato o disattivato |
| `volumeLevel(int)` | livello del volume da 0 a 100, se la TV lo comunica |
| `volumeStep(bool)` | un passo di volume, su (`true`) o giù |

Per aggiungerne una:

1. crea `src/tv_<tipo>.h` e `src/tv_<tipo>.cpp` con una classe che estende `TvSource`, sul modello di `src/tv_lg_webos.cpp`;
2. aggiungi una riga a `TV_TYPES` in `src/tv_source.cpp`: identificativo, nome, porta predefinita, se offre un nuovo pairing, funzione che crea l'oggetto.

Il menu "Tipo di TV" dell'interfaccia web si aggiorna da solo.

Requisiti per un'integrazione:

* `disconnected` va segnalato una sola volta per ogni spegnimento, `muteChanged` solo quando lo stato cambia davvero;
* `loop()` non deve bloccare: niente attese lunghe, usare client non bloccanti o con timeout brevi;
* i dati ricevuti dalla TV vanno trattati come non fidati: limitare dimensioni e validare prima di usarli.

## Il segnale IR

`IrSender` costruisce la stessa sequenza di lircd (`lib/transmit.c`) per i telecomandi a codifica di spazio o di impulso: intestazione, bit dal più significativo, impulso finale, poi la pausa. Con `CONST_LENGTH` la pausa comprende la trama.

Per il Cambridge 540R: NECx, intestazione 4512/4512 µs, bit 1 = 564/1692 µs, bit 0 = 564/564 µs, impulso finale 564 µs, trama di 108 ms, portante 38,4 kHz al 50% quando l'uscita è modulata.

L'importazione da `lircd.conf` è fatta nel browser (`web/index.html`, funzioni `parseLircd` e `convert`). Unisce `pre_data`, codice e `post_data` in un solo codice fino a 32 bit; con `REVERSE` inverte ogni parte separatamente, come lircd; `min_repeat` diventa il numero di trame per comando.

## Argomenti MQTT

`XXXXXX` sono le ultime 6 cifre esadecimali del MAC della scheda.

| Argomento | Contenuto |
| --- | --- |
| `tv-ir-bridge/XXXXXX/status` | `online` / `offline` (last will) |
| `tv-ir-bridge/XXXXXX/state` | JSON: `{"amp":"ON","mute":"OFF","tv":"on","volume":23,"rssi":-58}` |
| `tv-ir-bridge/XXXXXX/amp/set` | `ON` / `OFF` |
| `tv-ir-bridge/XXXXXX/mute/set` | `ON` / `OFF` |
| `tv-ir-bridge/XXXXXX/volume_up/press` | qualsiasi messaggio |
| `tv-ir-bridge/XXXXXX/volume_down/press` | qualsiasi messaggio |
| `homeassistant/<componente>/tv-ir-bridge-XXXXXX/<oggetto>/config` | configurazioni del rilevamento automatico |

Il bridge ascolta anche `homeassistant/status`: quando Home Assistant si riavvia, ripubblica configurazioni e stato.

## API web

Tutte le risposte sono JSON. Le richieste che modificano qualcosa devono avere l'intestazione `X-Bridge: 1` e, una volta impostata la password, l'autenticazione HTTP Basic con utente `admin`.

| Metodo e percorso | Uso |
| --- | --- |
| `GET /` | pagina web (compressa gzip) |
| `GET /api/status` | stato, registro eventi |
| `GET /api/settings` | impostazioni (senza password) |
| `POST /api/settings` | salva impostazioni e dispositivo |
| `POST /api/ir` | `{"cmd":"vol_up"}`: invia un comando |
| `POST /api/action` | `{"action":"reboot"}` e simili |
| `POST /api/password` | imposta la password; senza password già impostata è l'unica modifica permessa |
| `POST /update` | caricamento del firmware (multipart) |

## Strumenti di verifica

Girano sul computer, senza scheda. Richiedono una compilazione PlatformIO già fatta, per le librerie in `.pio/libdeps`.

| Strumento | Cosa fa | Requisiti |
| --- | --- | --- |
| `tools/preview/render.sh` | compila sul PC il codice delle schermate e genera le anteprime, compreso `docs/display.png` | `g++`, Python con `Pillow` e `qrcode` |
| `tools/ha_discovery_test/check.sh` | genera i messaggi per Home Assistant e ne verifica JSON, dimensioni e modelli | `g++`, Python con `jinja2` |
| `tools/docs_screenshots/shoot.js` | rigenera gli screenshot dell'interfaccia web in `docs/` con dati di esempio | Node.js con Playwright |

Dopo aver cambiato una schermata o la pagina web, rigenera le immagini:

```bash
tools/preview/render.sh && cp tools/preview/out/screens.png docs/display.png
```

```bash
node tools/docs_screenshots/shoot.js
```

## Integrazione continua

`.github/workflows/build.yml` compila entrambe le schede e lancia le verifiche a ogni push e pull request. `.github/workflows/release.yml`, su un tag `v*`, compila e allega alla release `firmware.bin` e `factory.bin` per ciascuna scheda.

Per pubblicare una versione: aggiorna `FW_VERSION` in `src/version.h` e `CHANGELOG.md`, poi crea il tag.

```bash
git tag v0.9.0
```

```bash
git push origin v0.9.0
```
