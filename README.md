# TV IR Bridge

[![Build](https://github.com/netrace/tv-ir-bridge-esp32/actions/workflows/build.yml/badge.svg)](https://github.com/netrace/tv-ir-bridge-esp32/actions/workflows/build.yml)
[![Licenza: GPL v3](https://img.shields.io/badge/licenza-GPL%20v3-blue.svg)](LICENSE)
![Piattaforma: ESP32-S3](https://img.shields.io/badge/piattaforma-ESP32--S3-orange.svg)

**Accendi la TV e si accende anche l'amplificatore. Alzi il volume dal telecomando della TV e sale quello dell'amplificatore.**

TV IR Bridge è un firmware per la scheda **Waveshare ESP32-S3-ePaper-1.54** che tiene un amplificatore comandato a infrarossi sincronizzato con la TV: accensione, spegnimento, volume e muto. In più lo rende controllabile da **Apple Casa** e, se vuoi, da **Home Assistant**, e mostra lo stato su un piccolo display e-ink.

È nato per un Cambridge Audio 540R collegato a una TV LG, ma l'amplificatore si configura dal browser (profili pronti o importazione da file `lircd.conf`) e la TV è un'integrazione intercambiabile.

<p align="center">
  <img src="docs/display.png" width="760" alt="Le schermate del display e-ink: configurazione WiFi, abbinamento a Casa con QR code, volume della TV, muto, amplificatore spento">
</p>

> **Stato del progetto: versione 0.9, prima versione pubblica.** Il firmware compila e ogni parte è stata verificata al computer (vedi la colonna "Verificato" più sotto), ma non è ancora stato provato su una scheda reale. Se lo provi, racconta com'è andata nelle [issue](https://github.com/netrace/tv-ir-bridge-esp32/issues).

## Indice

* [Come funziona](#come-funziona)
* [Cosa c'è e cosa no](#cosa-cè-e-cosa-no)
* [Cosa serve](#cosa-serve)
* [Collegamento](#collegamento)
* [Installazione](#installazione)
* [Primo avvio](#primo-avvio)
* [Interfaccia web](#interfaccia-web)
* [Apple Casa](#apple-casa)
* [Home Assistant](#home-assistant)
* [Altri amplificatori](#altri-amplificatori)
* [Spegnimento di sicurezza](#spegnimento-di-sicurezza)
* [Sicurezza](#sicurezza)
* [Domande frequenti](#domande-frequenti)
* [Contribuire](#contribuire)
* [Licenza](#licenza)

## Come funziona

```mermaid
flowchart LR
    TV["TV LG webOS"] -- "WiFi: accensione,<br/>volume, muto" --> B["TV IR Bridge<br/>ESP32-S3 + e-ink"]
    B -- "segnale IR via cavo<br/>(o LED infrarosso)" --> AMP["Amplificatore<br/>Cambridge 540R"]
    CASA["Apple Casa"] <-- "HomeKit" --> B
    HA["Home Assistant<br/>(facoltativo)"] <-- "MQTT" --> B
    WEB["Browser"] <-- "configurazione" --> B
```

Il bridge si collega alla TV via WiFi e ne ascolta gli eventi. Quando la TV si accende, si spegne, cambia volume o va in muto, il bridge manda il comando corrispondente all'amplificatore, con un cavo collegato all'ingresso di controllo oppure con un LED infrarosso.

## Cosa c'è e cosa no

### Funzioni disponibili

| Funzione | Verificato |
| --- | --- |
| TV accesa e spenta → amplificatore acceso e spento | compilazione ¹ |
| Volume su e giù e muto dalla TV → amplificatore | compilazione ¹ |
| Segnale IR identico a quello di lircd 0.9.4c | al PC: sequenza di impulsi confrontata |
| Uscita diretta (Control Bus, senza portante) o modulata (LED, IR Emitter In) | al PC |
| Apple Casa: accensione, volume e muto dal Telecomando del Centro di Controllo | compilazione |
| Abbinamento a Casa con QR code sul display | al PC: schermata generata dal codice |
| Display e-ink con 12 schermate | al PC: anteprime generate dal codice |
| Interfaccia web, anche da telefono, con tema chiaro e scuro | browser, con dati simulati |
| Amplificatori configurabili: profili, importazione `lircd.conf`, codici toggle | browser, con file lircd reali e di prova |
| Home Assistant via MQTT con rilevamento automatico | al PC: messaggi e modelli verificati |
| Spegnimento di sicurezza mentre la TV è spenta | compilazione |
| Aggiornamento del firmware dal browser | compilazione |
| Password, protezione CSRF e DNS rebinding | browser (lato pagina) |

¹ Il protocollo webOS è lo stesso del progetto Node.js da cui questo deriva, che funzionava con la stessa TV.

### Cosa non c'è

| Non supportato | Note |
| --- | --- |
| TV di marche diverse da LG webOS | la struttura è pronta: vedi [Sviluppo](docs/sviluppo.md#aggiungere-un-tipo-di-tv) |
| Telecomandi IR RC5, RC6 o con codici raw | solo protocolli a spazio o impulso fino a 32 bit (NEC, NECx, Sony e simili) |
| Volume assoluto sull'amplificatore | l'amplificatore riceve solo passi su e giù |
| Stato reale dell'amplificatore | l'IR va in una sola direzione: il bridge non sa se qualcuno usa il telecomando originale |
| Accesso da Internet, HTTPS | pensato per la rete di casa |
| Interfaccia in altre lingue | per ora solo italiano |
| Altre schede | solo Waveshare ESP32-S3-ePaper-1.54 (V1 e V2) |

### Idee per il futuro

* **HDMI CEC**: un'integrazione TV valida per quasi tutte le marche
* **ricevitore IR**: imparare i tasti volume del telecomando di qualsiasi TV
* integrazioni Sony Bravia, Samsung, Philips
* interfaccia in inglese

## Cosa serve

| Componente | Note |
| --- | --- |
| [Waveshare ESP32-S3-ePaper-1.54](https://www.waveshare.com/esp32-s3-epaper-1.54.htm) bianco e nero | non la versione a colori "G", che si aggiorna in 20 secondi. Meglio la **V2** (8 MB di flash) |
| cavo RCA | uno vecchio da tagliare, o una presa RCA volante |
| resistenza da 1 kΩ | protegge il pin della scheda |
| alimentatore USB C | la scheda resta sempre accesa |
| TV LG webOS | con "LG Connect Apps" attivo nelle impostazioni di rete |

## Collegamento

<p align="center"><img src="docs/wiring.svg" width="760" alt="Schema: pin 1 (GPIO1) del connettore della scheda, resistenza da 1 kΩ, centrale della presa RCA; pin 6 (GND) alla calza; RCA nell'ingresso Control Bus In del Cambridge 540R"></p>

Il Cambridge 540R ha sul retro l'ingresso **Control Bus**, una presa RCA che accetta i comandi del telecomando come segnale elettrico **non modulato** (livello TTL). Il segnale esce direttamente da un pin della scheda: non servono LED né transistor.

| Pin del connettore 2×6 | Segnale | Va a |
| --- | --- | --- |
| 1 | GPIO1 | centrale della RCA, con la resistenza da 1 kΩ in serie |
| 6 | GND | calza (esterno) della RCA |

Nell'interfaccia web, sezione Dispositivo, l'uscita deve essere **"Diretta, senza portante"**, che è il valore predefinito.

<details>
<summary>Alternative: presa IR Emitter In o LED infrarosso</summary>

* **Presa IR Emitter In** (jack): accetta comandi **modulati**. Stesso collegamento, uscita "Modulata".
* **LED infrarosso**: uscita "Modulata", LED pilotato da un transistor NPN (`2N2222` o `BC547`). GPIO1 alla base tramite 1 kΩ, emettitore a GND (pin 6), collettore al catodo del LED, anodo del LED a VSYS (pin 2) tramite una resistenza da 47 a 100 Ω. Non collegare il LED direttamente al pin.

Se l'amplificatore non risponde, prova la polarità "Invertita": alcuni ingressi si aspettano il segnale alto a riposo e basso durante gli impulsi.
</details>

<details>
<summary>Perché sul Raspberry Pi funzionava solo lircd 0.9.4c</summary>

Questo progetto nasce da un bridge in Node.js su Raspberry Pi con `lircd`, che funzionava solo con la versione 0.9.4c. Il codice di lircd che costruisce gli impulsi (`lib/transmit.c`) è identico tra la 0.9.4c e la 0.10.1. La differenza stava con ogni probabilità nel driver: il vecchio modulo `lirc_rpi` poteva generare il segnale senza portante (`softcarrier=0`), mentre `gpio-ir-tx` lo modula a 38,4 kHz, cosa che il Control Bus non si aspetta.

Questo firmware riproduce la stessa sequenza di lircd 0.9.4c: NECx, intestazione 4512/4512 µs, 32 bit dal più significativo, impulso finale 564 µs, trama di 108 ms. La genera la periferica RMT dell'ESP32, quindi il WiFi non la disturba.
</details>

## Installazione

### Dal browser, senza installare nulla

1. Scarica `tv-ir-bridge-v2-factory.bin` (o `-v1-` per la V1) dall'ultima [release](https://github.com/netrace/tv-ir-bridge-esp32/releases).
2. Collega la scheda al computer con un cavo USB C.
3. Apri il flasher web di Espressif, [ESP Tool](https://espressif.github.io/esptool-js/), con Chrome o Edge, e premi "Connect".
4. Indirizzo `0x0`, scegli il file `factory.bin` e premi "Program". La prima volta conviene premere prima "Erase Flash".

### Con PlatformIO

Serve [PlatformIO](https://platformio.org/), da riga di comando o come estensione di VS Code.

```bash
pio run -e waveshare_epaper_v2 -t upload
```

Per la V1 usa `-e waveshare_epaper_v1`. Non c'è nessun file di configurazione da modificare: tutto si imposta dal display e dal browser.

### Aggiornamenti successivi

Dall'interfaccia web, sezione Manutenzione, carica il file `firmware.bin` della nuova release. Non serve più il cavo.

## Primo avvio

1. **WiFi.** Il display mostra la rete `TV-IR-Bridge` e una password generata a caso. Collegati con il telefono: si apre la pagina di configurazione (altrimenti vai su `192.168.4.1`). Scegli la tua rete e inserisci la password. Il campo "codice di abbinamento" di quella pagina viene ignorato: vale quello mostrato sul display.
2. **Casa.** Dopo il riavvio il display mostra un QR code. Nell'app Casa scegli "Aggiungi accessorio" e inquadralo. Casa avviserà che l'accessorio non è certificato: è normale.
3. **Password.** Apri `http://tv-ir-bridge.local`, o l'indirizzo che compare sul display, e imposta una password. Finché non c'è, nessuna impostazione si può modificare.
4. **TV.** Inserisci l'IP della TV e salva. Accendi la TV e accetta la richiesta di autorizzazione che compare sullo schermo.

Conviene dare alla TV un indirizzo IP fisso, con una prenotazione DHCP nel router.

## Interfaccia web

<p align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="docs/web-status-dark.png">
    <img src="docs/web-status.png" width="400" alt="Interfaccia web: stato di amplificatore, volume della TV, TV, Casa e Home Assistant, con i pulsanti di prova dei comandi IR">
  </picture>
</p>

| Dispositivo | Impostazioni |
| --- | --- |
| <img src="docs/web-device.png" width="360" alt="Sezione Dispositivo durante l'importazione di un file lircd: ogni funzione associata a un tasto del telecomando"> | <img src="docs/web-settings.png" width="360" alt="Sezione Impostazioni: TV, nome in Casa, Home Assistant, limite eventi volume e spegnimento di sicurezza"> |

L'interfaccia, su `http://tv-ir-bridge.local`, permette di:

* vedere lo stato in tempo reale e il registro degli eventi;
* provare ogni comando IR;
* scegliere l'amplificatore: profilo, importazione da `lircd.conf`, codici, protocollo, tipo di uscita;
* impostare TV, nome in Casa, Home Assistant, limite eventi volume e spegnimento di sicurezza;
* rifare il pairing con la TV, scollegare da Casa, cambiare WiFi, riavviare, tornare alle impostazioni di fabbrica;
* aggiornare il firmware.

**Tasto BOOT** della scheda: una pressione breve accende o spegne l'amplificatore. Tenuto premuto 10 secondi cancella WiFi e password web, e riapre la configurazione.

## Apple Casa

L'amplificatore appare in Casa come **Televisore**:

* acceso e spento dall'app Casa, da Siri e dalle automazioni;
* volume e muto dal **Telecomando** del Centro di Controllo, anche con i tasti volume dell'iPhone;
* quando la TV cambia accensione o muto, Casa si aggiorna da sola.

## Home Assistant

Facoltativo e spento di default. Serve un broker MQTT, di solito l'add-on **Mosquitto broker** con l'integrazione **MQTT**.

1. Nell'interfaccia web del bridge, sezione Home Assistant (MQTT): attiva l'integrazione e inserisci indirizzo, utente e password del broker.
2. In Home Assistant compare un nuovo dispositivo, senza scrivere YAML.

| Entità | Tipo | Note |
| --- | --- | --- |
| Amplifier | interruttore | accende e spegne |
| Mute | interruttore | |
| Volume up, Volume down | pulsanti | un passo di volume |
| TV volume | sensore | 0 a 100, "non disponibile" a TV spenta |
| TV | sensore | `on`, `off`, `pairing`, `not_configured` |
| WiFi signal | sensore diagnostico | dBm |

HomeKit e Home Assistant funzionano insieme. Gli argomenti MQTT sono descritti in [Sviluppo](docs/sviluppo.md#argomenti-mqtt).

## Altri amplificatori

Nella sezione **Dispositivo** dell'interfaccia web:

* **profilo Cambridge Audio 540R**, completo;
* **profili di protocollo** NEC, NECx (Samsung) e Sony SIRC 12, 15 e 20 bit, con i tempi standard e i codici da inserire;
* **importazione da `lircd.conf`**: incolli il file del telecomando, per esempio dall'[archivio dei telecomandi LIRC](https://lirc-remotes.sourceforge.net/remotes-table.html). La pagina legge tempi e codici e riconosce da sola i tasti più comuni. Gestisce `pre_data`, `post_data`, `REVERSE`, `CONST_LENGTH` e `min_repeat`;
* **codici a mano**, in esadecimale come nei file lircd.

Molti apparecchi hanno un solo tasto per accendere e spegnere, o per il muto. In quel caso si usa il codice **toggle**: il bridge lo invia solo quando lo stato deve davvero cambiare.

## Spegnimento di sicurezza

Mentre la TV è spenta, il bridge ripete `AMP_OFF` a intervalli regolari: ogni 10 minuti di default, configurabile da 1 a 240. Rimedia a un comando perso o a un'accensione fatta con il telecomando originale.

Per non spegnere l'amplificatore quando non deve:

* funziona solo con un codice `AMP_OFF` dedicato, perché ripetere un toggle accenderebbe l'apparecchio;
* funziona solo con il WiFi connesso, perché senza rete il bridge non sa se la TV è accesa;
* se accendi l'amplificatore a mano a TV spenta (da Casa, dal web, dal tasto o da Home Assistant), si sospende finché la TV non si riaccende. Questa eccezione si può disattivare.

## Sicurezza

* **Password obbligatoria** prima di qualsiasi modifica (utente `admin`). Si azzera solo con il tasto BOOT, quindi serve l'accesso fisico.
* **Protezione CSRF**: una pagina di un altro sito non può comandare il bridge, nemmeno con la password salvata nel browser.
* **Protezione DNS rebinding**: il bridge risponde solo alle richieste indirizzate a sé.
* **Rete di configurazione** con password casuale a ogni avvio, che si chiude da sola dopo 5 minuti.

Il bridge è pensato per la rete di casa: l'interfaccia usa HTTP senza cifratura, e **non va esposto su Internet**. I limiti noti sono descritti in [SECURITY.md](SECURITY.md), insieme a come segnalare una vulnerabilità.

## Domande frequenti

<details>
<summary>L'amplificatore non risponde</summary>

1. Nell'interfaccia web premi "Accendi" tra i comandi IR e guarda il registro eventi: deve comparire `IR AMP_ON da web`.
2. Controlla i collegamenti: pin 1 al centrale della RCA tramite la resistenza, pin 6 alla calza.
3. Nella sezione Dispositivo prova la polarità "Invertita", poi l'uscita "Modulata".
4. Con l'uscita modulata e un LED, inquadra il LED con la fotocamera del telefono: deve lampeggiare.
</details>

<details>
<summary>La TV non si collega</summary>

* Controlla l'IP della TV nelle impostazioni.
* Sulla TV attiva "LG Connect Apps" (o "Mobile TV On") nelle impostazioni di rete.
* Al primo collegamento la TV chiede di autorizzare il bridge: se non hai accettato, usa "Nuovo pairing con la TV" in Manutenzione.
</details>

<details>
<summary>Ho dimenticato la password dell'interfaccia web</summary>

Tieni premuto il tasto BOOT per 10 secondi: si cancellano WiFi e password, e la scheda riapre la rete di configurazione. Gli abbinamenti con Casa e con la TV restano.
</details>

<details>
<summary>L'immagine sul display è capovolta</summary>

Cambia `EPD_ROTATION` in `src/board.h` e ricompila.
</details>

<details>
<summary>Posso usarlo con un'altra TV?</summary>

Oggi solo con le LG webOS. La TV è però un'integrazione intercambiabile: aggiungerne una significa scrivere una classe e registrarla. Vedi [Sviluppo](docs/sviluppo.md#aggiungere-un-tipo-di-tv).
</details>

## Contribuire

Segnalazioni e contributi sono benvenuti: leggi [CONTRIBUTING.md](CONTRIBUTING.md). Struttura del codice, strumenti di verifica e istruzioni per aggiungere una TV sono in [docs/sviluppo.md](docs/sviluppo.md).

## Licenza

[GNU General Public License v3.0 o successiva](LICENSE). Le librerie e il codice di terze parti, con le rispettive licenze, sono elencati in [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).

Questo progetto non è affiliato né approvato da LG Electronics, Cambridge Audio, Apple, Home Assistant o Waveshare. I nomi e i marchi citati appartengono ai rispettivi proprietari. L'accessorio HomeKit non è certificato da Apple ed è destinato a un uso personale e non commerciale.
