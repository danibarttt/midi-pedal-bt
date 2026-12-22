# Pedale di espressione BLE MIDI (ESP32)

Firmware per un pedale di espressione DIY basato su ESP32: legge un potenziometro
(M-Audio EX-P) su GPIO34 e invia la posizione come MIDI Control Change 11
(Expression), canale 1, valori 0-127, via Bluetooth LE MIDI.
Un display OLED 0,96" I2C: se il Bluetooth non è collegato mostra solo
`BT: in attesa`; quando è collegato mostra lo stato del wah (`ACCESO` /
`SPENTO` in grande) e in piccolo il valore MIDI corrente inviato (solo quando
il wah è acceso, altrimenti `MIDI --`).

## Hardware

| Parte | Dettaglio |
| --- | --- |
| Scheda | LAFVIN ESP32 ESP-WROOM-32 DevKit, 30 pin, micro-USB |
| Alimentazione | power bank USB tramite porta micro-USB della scheda |

### Collegamenti

| Da | A |
| --- | --- |
| Potenziometro estremo 1 | 3V3 |
| Potenziometro estremo 2 | GND |
| Potenziometro cursore | GPIO34 (ADC1_CH6, solo ingresso) |
| Condensatore 100 nF (opzionale) | tra GPIO34 e GND |
| Display OLED VCC | 3V3 |
| Display OLED GND | GND |
| Display OLED SDA | GPIO21 |
| Display OLED SCL | GPIO22 |

Il display è assunto come SSD1306 128x64 a indirizzo I2C 0x3C.
Sono usati GPIO21/22 di default per l'I2C hardware dell'ESP32.

## Versioni testate

| Componente | Versione |
| --- | --- |
| `arduino-cli` | 1.6.1 (macOS arm64) |
| Core `esp32:esp32` | 3.3.12 |
| `U8g2` (olikraus) | 2.36.19 |
| `ESP32-BLE-MIDI` (max22-) | 0.4.0 |
| `NimBLE-Arduino` | 2.6.1 (dipendenza automatica di ESP32-BLE-MIDI) |

FQBN: `esp32:esp32:esp32` ("ESP32 Dev Module").
Le versioni sono fissate anche in `sketch.yaml` nella profile `pedale`.

## Installazione dell'ambiente

```bash
brew install arduino-cli
arduino-cli core update-index
arduino-cli core install esp32:esp32@3.3.12
arduino-cli lib install "U8g2@2.36.19" "ESP32-BLE-MIDI@0.4.0"
```

In alternativa, dalla cartella dello sketch si può usare il profilo di
`sketch.yaml`, che installa da solo core e librerie alle versioni indicate:

```bash
arduino-cli compile --profile pedale
```

## Compilazione

```bash
cd esp32-expression-pedal
arduino-cli compile --fqbn esp32:esp32:esp32
```

## Caricamento (upload)

Collega la scheda via USB, poi:

```bash
arduino-cli board list
```

Individua la porta (es. `/dev/cu.usbserial-0001` o `/dev/cu.wchusbserial...`) e:

```bash
arduino-cli upload -p <porta> --fqbn esp32:esp32:esp32
```

Se la scheda non viene riconosciuta, tieni premuto il pulsante BOOT mentre
colleghi il cavo, poi rilascialo e riprova l'upload. Alcuni DevKit LAFVIN
usano il chip USB-serial CH340 (driver disponibile su macOS); altri usano
CP2102.

## Calibrazione

Il display del firmware normale mostra solo stato BT, stato wah e valore MIDI.
I valori di calibrazione sono già impostati nel codice per il prototipo
(M-Audio EX-P): `ADC_MIN = 0`, `ADC_MAX = 3825`, `INVERTI = false`
(valore MIDI 0 a pedale giù, 127 a pedale su).
Cavo del pedale: filo rosso = cursore (GPIO34), nero = GND, bianco = 3V3.

Per ricalibrare (se si cambia potenziometro/pedale): aggiungere
temporaneamente al display `raw`/`min`/`max` (o usare uno sketch di diagnostica
seriale che stampa `analogRead(34)`), muovere il pedale tutto su e tutto giù,
leggere i valori e impostarli in `ADC_MIN`/`ADC_MAX`; se il valore va al
contrario impostare `INVERTI = true`, poi ricompilare e ricaricare.

## Display nero o immagine spostata

Se lo schermo resta nero o l'immagine appare spostata, il display potrebbe
montare un controller SH1106 invece di SSD1306. In `esp32-expression-pedal.ino`
sostituisci la riga:

```cpp
U8G2_SSD1306_128X64_NONAME_F_HW_I2C display(U8G2_R0, U8X8_PIN_NONE);
```

con:

```cpp
U8G2_SH1106_128X64_NONAME_F_HW_I2C display(U8G2_R0, U8X8_PIN_NONE);
```

Verifica anche i collegamenti (VCC a 3V3, GND a GND, SDA a GPIO21, SCL a GPIO22)
e che l'indirizzo I2C sia 0x3C.

## Uso con macOS e AmpliTube 5

1. Accendi la scheda (power bank o USB). Il display mostra `BT: in attesa`.
2. Su macOS apri **Utility Audio MIDI** → menu **Finestra** → **Mostra MIDI
   Studio** → icona **Bluetooth** nella barra strumenti (finestra
   "Configurazione Bluetooth").
3. Nella finestra Bluetooth MIDI seleziona il dispositivo trovato (spesso
   mostrato con un UUID finché non è connesso) e clicca **Connetti**.
   Il display mostra `BT: connesso`.
4. In AmpliTube 5 (standalone) apri **AUDIO/MIDI** e imposta **MIDI Input**
   su `ANY` (o seleziona il pedale). Usa **MIDI Learn** sul controllo wah
   muovendo il pedale (canale 1, CC 11).
5. Se il valore MIDI non arriva, controllalo con **MIDI Monitor** di Snoize
   e verifica che il dispositivo sia connesso in Configurazione Bluetooth.

## Accensione/spegnimento del wah (auto-engage)

Il wah si accende automaticamente appena il pedale esce dal fondo corsa
(valore MIDI > 0) e si spegne tenendo il pedale a fondo corsa (valore 0) per
più di 1 secondo. A ogni cambio di stato viene inviato un Control Change sul
**CC 20** (canale 1). Attenzione: il parametro `Wah Bypass` di AmpliTube è
invertito, quindi il firmware invia **0 = wah acceso** (non bypassato) e
**127 = wah spento** (bypassato). Sul display
compare `ACCESO` / `SPENTO` e, se acceso, il valore MIDI in piccolo (lo stato
Bluetooth non viene mostrato quando è connesso).

In AmpliTube l'assegnazione va fatta nella schermata **Impostazioni → CONTROL →
CONTROL CHANGE → PRESET**, sulla riga **Wah Bypass** con **CC 20** (Receive
Channel 1), tramite il pulsante **LEARN** (con Min 0%, Max 100%, Latch OFF).
Alla connessione il firmware invia subito anche lo stato corrente del wah.

Attenzione al MIDI Learn: AmpliTube cattura il primo CC che riceve, quindi se
muovete il pedale durante il Learn viene appreso il CC 11 (Expression) invece
del CC 20. In quel caso, dalla cartella `esp32-expression-pedal`, usate lo
sketch temporaneo in `../tools/learn_cc20` (invia solo CC 20, 127/0 alternati
ogni 1 s, nessun CC 11):

```bash
arduino-cli compile --fqbn esp32:esp32:esp32 ../tools/learn_cc20
arduino-cli upload -p <porta> --fqbn esp32:esp32:esp32 ../tools/learn_cc20
```

Ricollegate il Bluetooth, attivate il Learn del bypass in AmpliTube, aspettate
2-3 secondi senza toccare il pedale, salvate il preset di AmpliTube e
ricaricate il firmware principale. Dopo ogni upload la connessione BLE cade e
va rifatta da Configurazione Bluetooth.

Nota: all'accensione il wah parte acceso; se il pedale è già a fondo corsa,
dopo 1 secondo si spegne. Basta muovere il pedale perché torni acceso.
I valori MIDI <= 1 vengono agganciati a 0 per evitare raffiche CC 11 0/1
dovute al rumore dell'ADC a fondo corsa.

Ogni volta che si ricarica il firmware la scheda si riavvia e la connessione
BLE cade: riconnettersi dalla finestra Configurazione Bluetooth di macOS.

## Note sul comportamento

- Il valore MIDI viene inviato solo quando cambia (e subito dopo una
  riconnessione Bluetooth, per allineare il ricevitore alla posizione attuale).
- Il filtro è una media mobile esponenziale (`0.85` vecchio + `0.15` nuovo).
- Il display si ridisegna al massimo ogni 60 ms per non bloccare l'invio MIDI;
  l'invio del CC avviene comunque nel loop ogni ~5 ms.
- Verificato su hardware (prototipo con M-Audio EX-P, display 0,96", macOS):
  lettura ADC, calibrazione, visualizzazione sul display, connessione BLE MIDI,
  invio CC 11 e controllo del wah con MIDI Learn in AmpliTube 5.
- Non verificati: uso prolungato con power bank e tenuta meccanica/stabilità
  dell'enclosure (fuori ambito per ora).
