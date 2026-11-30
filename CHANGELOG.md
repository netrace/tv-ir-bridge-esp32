# Cronologia delle versioni

Il formato segue [Keep a Changelog](https://keepachangelog.com/it-IT/1.1.0/) e le versioni seguono il [versionamento semantico](https://semver.org/lang/it/).

## [Non rilasciato]

## [0.9.0] - 2026-11-30

Prima versione pubblica. Compila e ogni parte è verificata al computer, ma non è ancora stata provata su una scheda reale.

### Aggiunto

* Sincronizzazione TV LG webOS e amplificatore: accensione, spegnimento, volume e muto.
* Trasmettitore IR sulla periferica RMT con la stessa sequenza di lircd 0.9.4c; uscita diretta (Control Bus) o modulata.
* Accessorio Apple Casa di tipo Televisore, con abbinamento tramite QR code sul display.
* Display e-ink con le schermate di configurazione, abbinamento e stato.
* Interfaccia web con stato, prove IR, configurazione, manutenzione e aggiornamento del firmware.
* Amplificatori configurabili: profilo Cambridge Audio 540R, profili NEC, NECx e Sony, importazione da `lircd.conf`, codici toggle.
* Integrazione facoltativa con Home Assistant via MQTT e rilevamento automatico.
* Spegnimento di sicurezza mentre la TV è spenta.
* Integrazioni TV intercambiabili tramite l'interfaccia `TvSource`.
* Protezioni: password obbligatoria, CSRF, DNS rebinding, password casuale per la rete di configurazione.
* Supporto per le schede Waveshare ESP32-S3-ePaper-1.54 V1 e V2.

[Non rilasciato]: https://github.com/netrace/tv-ir-bridge-esp32/compare/v0.9.0...HEAD
[0.9.0]: https://github.com/netrace/tv-ir-bridge-esp32/releases/tag/v0.9.0
