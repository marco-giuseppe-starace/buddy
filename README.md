# Buddy

*Buddy is an animated companion that lives on an old Android tablet reborn with Linux, or on a small ESP32 display. It monitors your PC, dances to your music, reacts to touch and needs looking after. Documentation and code comments are in Italian.*

Buddy è un personaggio animato per un vecchio tablet riportato in vita con Linux, oppure per una schedina ESP32 con schermo. Tiene d'occhio il PC, balla con la musica, reagisce quando lo tocchi e si fa accudire.

![Il Menu](immagini/menu.png)

| Monitor del PC | Tasti per la musica |
|---|---|
| ![Monitor](immagini/monitor.png) | ![Audio](immagini/audio.png) |

| Scrivania | Cosa sta facendo Claude Code |
|---|---|
| ![Scrivania](immagini/scrivania.png) | ![Claude](immagini/claude.png) |

![Buddy da accudire](immagini/cura.png)

## Cosa fa

| | Tablet | ESP32 |
|---|:-:|:-:|
| Espressioni e reazioni al tocco | sì | sì |
| Monitor del PC: carico, temperature, memoria, ventole | sì | sì |
| Tasti per audio, programmi e comandi del PC | sì | sì |
| Balla con la musica, canta quando sente una voce, mostra il titolo | sì | sì |
| Mostra le sessioni di Claude Code (facoltativo) | sì | sì |
| Imita il programma aperto sul PC | sì | no |
| Voce, e ripete quello che dici | sì | no |
| Fame, sonno, bagnetto e gioco; di notte dorme | sì | no |
| Ti segue con lo sguardo usando la fotocamera | sì | no |
| Menu in stile anni '80 | sì | no |
| Scrivania: ora, meteo, notizie, PC, rete e canzone con le barre | sì | no |
| Pagina Claude: le azioni di Claude Code in diretta | sì | no |
| Buddy Configurator, per scegliere funzioni e tasti dal PC | sì | no |

## Hardware

- **ESP32:** "Cheap Yellow Display", 320x240, schermo ILI9341 e tocco XPT2046.
- **Tablet:** ZL10 con processore MediaTek MT6582, 1 GB di memoria, schermo 800x1280.
- **PC:** Windows, con Python.

> **Attenzione:** la parte Linux è scritta per quel preciso tablet. `finale/installa.sh` **cancella Android e tutti i dati**. Su un modello diverso può renderlo inutilizzabile.

## Avvio con la schedina ESP32

1. Con [PlatformIO](https://platformio.org), nella cartella `esp32/buddy`, imposta la tua porta in `platformio.ini` e carica il programma: `pio run -t upload`.
2. Nella cartella `esp32`, sul PC:
   ```
   python -m venv .venv
   .venv\Scripts\pip install -r requirements.txt
   avvia_monitor.bat
   ```
   Chiede i permessi di amministratore per leggere la temperatura del processore e le ventole.
3. Per avviarlo insieme a Windows, esegui `installa_avvio_automatico.ps1` come amministratore.

## Buddy Configurator

![Buddy Configurator](immagini/configuratore.png)

Programma per Windows che legge e cambia le impostazioni del tablet: tasti del Menu, funzioni, voce, luce, notizie, città del meteo e orari della nanna. Serve l'SDK di .NET 11; nella cartella `tablet-linux/configuratore`:

```
dotnet publish -c Release -r win-x64 --self-contained false -p:PublishSingleFile=true -o pubblicato
```

Si collega al tablet con la chiave `manutenzione` della cartella `tablet-linux/chiavi/`, quindi va lasciato dentro `tablet-linux/`.

## Come è organizzato

| Cartella | Contenuto |
|---|---|
| `esp32/` | programma del PC: sensori, musica, comandi, collegamento |
| `esp32/buddy/` | programma della schedina |
| `tablet-linux/app/` | lo stesso programma adattato al tablet, con le aggiunte |
| `tablet-linux/configuratore/` | Buddy Configurator, in C# |
| `tablet-linux/occhi/` | fotocamera e ricerca dei visi |
| `tablet-linux/suono/` | audio, tasti del volume e preparazione delle voci |
| `tablet-linux/finale/` | preparazione del sistema Linux |

`prepara.py` adatta al tablet i sorgenti della schedina senza modificarli. `app/tutto.sh` compila la versione di prova per PC e quella per il tablet, `app/prova_tutto.sh` esegue le prove.

## Cosa manca

Per ricostruire il sistema del tablet servono parti che non sono in questa repo:

- il kernel Linux e i sorgenti di [zh960-mainline-linux](https://github.com/dolbaras/zh960-mainline-linux);
- il firmware di Wi-Fi e touch, da prendere dal proprio tablet;
- le chiavi SSH, da creare nella cartella `chiavi/` (`monitor` e `manutenzione`) e da non pubblicare mai;
- le voci già pronte, da rigenerare con gli script in `suono/voci/`.

Questa parte è quindi un riferimento, non un'installazione pronta all'uso.

## Privacy

- Le immagini della fotocamera sono analizzate sul tablet, senza salvarle né inviarle. Buddy non riconosce chi è la persona. Chiudendogli gli occhi la fotocamera si spegne.
- Quello che Buddy ascolta per ripeterlo resta in memoria solo il tempo di ripeterlo.
- Al tablet arrivano il tipo e il nome del programma aperto, non i titoli delle finestre. Con la musica arriva anche il titolo della canzone.
- La pagina Claude riceve solo le azioni (tipo, nome del file o descrizione, esito) e soltanto mentre è aperta. Richieste e risposte non lasciano il PC. Il comando completo è spento di base. Un filtro nasconde ciò che somiglia a una password, ma non può essere perfetto.
- Per meteo e notizie il tablet contatta Open-Meteo, inviando le coordinate della città scelta, e il sito delle notizie, solo mentre la Scrivania è aperta. Per misurare la rete fa un ping a 1.1.1.1.
- Il collegamento Wi-Fi tra PC e tablet passa da SSH.

## Crediti e licenze

Il codice di questa repo è distribuito con licenza MIT (`LICENSE`), tranne le parti elencate qui sotto, che mantengono la loro. I testi completi sono in `LICENZE/`.

- Protocollo del Buddy per Claude: claude-desktop-buddy, Anthropic (`esp32/buddy/LICENSE-claude-desktop-buddy`).
- Ricerca dei visi: "pico" di Nenad Markus, licenza MIT (`tablet-linux/occhi/facefinder.LICENZA`).
- Riconoscimento dei suoni: YAMNet di Google, licenza Apache 2.0. `voce.npz` è un piccolo classificatore addestrato su MUSDB18, un insieme di brani destinato a usi non commerciali.
- Moduli per il kernel (`zl10-*.c`) e descrizione dell'hardware (`mt6582-zl10.dts`): GPL-2.0.
- Librerie: TFT_eSPI, XPT2046_Touchscreen, ArduinoJson.

Progetto personale, non affiliato ad Anthropic.
