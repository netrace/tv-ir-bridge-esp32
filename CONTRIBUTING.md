# Contribuire

Grazie per l'interesse! Segnalazioni, idee e codice sono benvenuti.

## Segnalare un problema

Apri una [issue](../../issues/new/choose) e scegli il modello adatto. Per un malfunzionamento indica:

* versione del firmware (in fondo all'interfaccia web) e della scheda (V1 o V2);
* modello di TV e di amplificatore, e come è collegato (Control Bus, IR Emitter In, LED);
* cosa ti aspettavi e cosa succede;
* il registro eventi dell'interfaccia web, o l'uscita di `pio device monitor`.

Prima di incollare registri o configurazioni togli password, indirizzi e codici di abbinamento.

Le **vulnerabilità di sicurezza** non vanno in una issue pubblica: segui [SECURITY.md](SECURITY.md).

## Proporre una modifica

1. Apri prima una issue per le modifiche importanti, così ne parliamo prima che tu ci lavori.
2. Crea un branch dal ramo `main`.
3. Verifica che compilino entrambe le schede:

   ```bash
   pio run -e waveshare_epaper_v2 -e waveshare_epaper_v1
   ```

4. Se tocchi schermate, pagina web o integrazione Home Assistant, lancia gli strumenti di verifica e aggiorna le immagini in `docs/`. Vedi [docs/sviluppo.md](docs/sviluppo.md#strumenti-di-verifica).
5. Aggiorna `CHANGELOG.md` nella sezione "Non rilasciato".
6. Apri la pull request descrivendo cosa cambia e come l'hai provato. Indica se l'hai provato su una scheda reale.

## Stile

* C++ nello stile del codice esistente: 2 spazi, nomi in `camelCase`, commenti in inglese nel codice.
* Testi dell'interfaccia e documentazione in italiano.
* La V1 ha poco spazio libero: per funzioni grandi valuta di renderle facoltative in compilazione.
* Ogni azione sull'amplificatore passa da `src/amp.cpp`, ogni dato ricevuto dall'esterno (TV, MQTT, web) va validato.

## Nuove integrazioni

Le integrazioni per altre TV sono particolarmente benvenute: la guida è in [docs/sviluppo.md](docs/sviluppo.md#aggiungere-un-tipo-di-tv). Anche i profili di altri amplificatori, se hai verificato i codici sul tuo apparecchio.

## Licenza dei contributi

Inviando un contributo accetti che sia distribuito con la stessa licenza del progetto, [GPL 3.0 o successiva](LICENSE).
