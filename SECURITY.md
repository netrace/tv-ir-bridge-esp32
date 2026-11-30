# Sicurezza

## Segnalare una vulnerabilità

Non aprire una issue pubblica. Usa la segnalazione privata di GitHub: scheda **Security** del repository, poi **Report a vulnerability**.

Indica cosa hai trovato, come riprodurlo e quale versione del firmware hai usato. Riceverai una risposta appena possibile; il progetto è mantenuto nel tempo libero, quindi non ci sono tempi garantiti.

## Versioni supportate

Le correzioni di sicurezza vengono fatte sull'ultima versione pubblicata.

## Modello di sicurezza

Il bridge è pensato per una **rete domestica fidata** e non va esposto su Internet.

Protezioni presenti:

* password obbligatoria prima di qualsiasi modifica dall'interfaccia web, autenticazione HTTP Basic con utente `admin`;
* le richieste che modificano qualcosa devono avere l'intestazione `X-Bridge: 1`, che un altro sito non può aggiungere senza un preflight CORS mai concesso (protezione CSRF);
* risposte solo alle richieste con intestazione `Host` uguale all'IP della scheda o a `tv-ir-bridge.local` (protezione DNS rebinding);
* rete di configurazione WiFi con password casuale a ogni avvio, chiusa dopo 5 minuti;
* dati ricevuti da TV, MQTT e web validati prima dell'uso; messaggi WebSocket della TV limitati a 15 KB e comandi MQTT a pochi caratteri;
* il recupero della password richiede l'accesso fisico (tasto BOOT per 10 secondi).

Limiti noti:

* l'interfaccia web usa HTTP senza cifratura: sulla rete locale la password viaggia codificata ma non cifrata;
* il certificato della TV LG è autofirmato e non viene verificato;
* MQTT usa la porta 1883 senza TLS: chi può scrivere sul broker può comandare l'amplificatore;
* password e chiavi sono salvate in chiaro nella memoria della scheda (NVS non cifrata): chi ha la scheda in mano può leggerle;
* l'aggiornamento del firmware dal web non verifica una firma: è protetto solo dalla password;
* la console seriale di HomeSpan sulla porta USB permette di cambiare WiFi e abbinamenti a chi ha accesso fisico.
