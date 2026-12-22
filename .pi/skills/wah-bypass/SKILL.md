---
name: wah-bypass
description: Riconfigura il bypass del wah in AmpliTube per il pedale di espressione BLE MIDI (CC 20) e ripristina il firmware corretto. Usala quando il bypass non si accende/spegne, quando si perde il preset di AmpliTube, o quando bisogna rifare il MIDI Learn del CC 20.
---

# Riconfigurare il bypass del wah (AmpliTube + pedale ESP32)

Questa skill serve a rifare l'assegnazione del **CC 20** al parametro **Wah
Bypass** di AmpliTube 5 e a verificare che il firmware invii i valori giusti.
Leggi prima `AGENTS.md` nella root del repo per hardware, pin e versioni.

## Fatti importanti (non cambiare)

- Firmware principale: `esp32-expression-pedal/esp32-expression-pedal.ino`
- Porta seriale tipica: `/dev/cu.usbserial-0001` (verificare con
  `arduino-cli board list`)
- FQBN: `esp32:esp32:esp32`
- Assegnazioni in AmpliTube (`Impostazioni → CONTROL → CONTROL CHANGE →
  PRESET`, Receive Channel **1**):
  - riga **Wah Wah** → **CC 11** (posizione del pedale, min 0%, max 100%)
  - riga **Wah Bypass** → **CC 20** (min 0%, max 100%, Curve 5, Latch OFF)
- **Attenzione all'inversione**: il parametro `Wah Bypass` di AmpliTube è
  invertito. Il firmware manda:
  - **CC 20 = 0** → wah **acceso** (`VALORE_WAH_ON`)
  - **CC 20 = 127** → wah **spento/bypassato** (`VALORE_WAH_OFF`)
- Comportamento firmware: appena il pedale esce da 0 il wah si accende; tenendo
  il pedale a 0 per più di 1 s il wah si spegne.
- Dopo **ogni upload** la scheda si riavvia e la connessione BLE cade: va
  rifatta da macOS.
- Le assegnazioni MIDI di AmpliTube sono legate al **preset**: va salvato,
  altrimenti si perdono.

## Procedura: rifare il MIDI Learn del CC 20

Il problema del Learn: AmpliTube cattura il primo CC che arriva; muovendo il
pedale arriva il CC 11 e Learn si chiude con quello sbagliato. Per questo si
usa lo sketch temporaneo che invia SOLO CC 20.

1. Ricorda all'utente di salvare il preset di AmpliTube (se ha modifiche).
2. Carica lo sketch temporaneo:
   ```bash
   cd /Users/daniele/Dev/midi-pedal-bt
   arduino-cli compile --fqbn esp32:esp32:esp32 tools/learn_cc20
   arduino-cli upload -p /dev/cu.usbserial-0001 --fqbn esp32:esp32:esp32 tools/learn_cc20
   ```
   (Lo sketch invia CC 20 con valori 127/0 alternati ogni 1 s e nessun
   CC 11. Il display resta spento: è normale.)
3. Guida l'utente (in italiano):
   1. Ricollega il pedale: **Utility Audio MIDI → Finestra → Mostra MIDI
      Studio → icona Bluetooth → Connetti** sul dispositivo (spesso mostrato
      come UUID).
   2. In AmpliTube apri **Impostazioni → CONTROL → CONTROL CHANGE → PRESET**.
   3. Se la riga `Wah Bypass` non esiste: seleziona il parametro/aggiungi con
      **ADD** e poi **LEARN**; se esiste, selezionala e premi **LEARN** (in
      basso a sinistra).
   4. Aspetta 2-3 secondi senza toccare il pedale: arriva CC 20 e viene
      assegnato.
   5. Verifica che la riga risulti `Wah Bypass | 20 | 0% | 100% | 5 | OFF`
      (o valori equivalenti) e premi **OK**.
   6. **Salva il preset** di AmpliTube (Save / Save As) e verifica che il
      bypass commuti una volta ogni ~1 s (normale con lo sketch di test).
4. Quando l'utente conferma, ricarica il firmware principale:
   ```bash
   arduino-cli compile --fqbn esp32:esp32:esp32 esp32-expression-pedal
   arduino-cli upload -p /dev/cu.usbserial-0001 --fqbn esp32:esp32:esp32 esp32-expression-pedal
   ```
5. Ricorda all'utente di ricollegare il BLE e di salvare il preset se cambia
   ancora qualcosa.

## Guida per l'utente (riepilogo da incollare)

1. Carico lo sketch di test: la scheda invia solo CC 20.
2. Ricollega il pedale da Configurazione Bluetooth (icona Bluetooth in MIDI
   Studio).
3. In AmpliTube: Impostazioni → CONTROL → CONTROL CHANGE → PRESET → riga
   `Wah Bypass` → **LEARN** → aspetta 2-3 s senza toccare il pedale → **OK**.
4. Salva il preset.
5. Ricarico il firmware normale; ricollega il BLE.
6. Muovi il pedale: display `ACCESO` e wah attivo; tienilo a fondo corsa >1 s:
   display `SPENTO` e wah bypassato; muovi di nuovo: si riaccende.

## Verifica e troubleshooting

- Verifica affidabile con **MIDI Monitor** (Snoize): muovendo il pedale si
  vedono `Control Change 11` (valori 0-127); al cambio stato si vede
  `Control Change 20` con **0** (ON) o **127** (OFF).
- Se il display non cambia stato: controlla `BT: connesso`, i fili del
  potenziometro (rosso→GPIO34, bianco→3V3, nero→GND) e la calibrazione
  (`ADC_MIN = 0`, `ADC_MAX = 3825`, `INVERTI = false`).
- Se il bypass va al contrario (si accende quando dovrebbe spegnersi e
  viceversa): in AmpliTube il parametro `Wah Bypass` è invertito; nel
  firmware devono essere `VALORE_WAH_ON = 0` e `VALORE_WAH_OFF = 127`.
  Se l'utente vuole invertire il comportamento, scambiare i due valori.
- Se si è assegnato per errore il selettore `AUTO / ON / OFF` del modello di
  wah: è un controllo a 3 stati, non il bypass; rifare il Learn sulla riga
  `Wah Bypass`.
- Se il bypass commuta da solo ogni 1 s: è rimasto caricato lo sketch
  `tools/learn_cc20`; ricaricare il firmware principale.
- Se il display resta nero: cavo/jumper del display o VCC/GND invertiti.
- Se `raw`/valore non cambiano: filo del potenziometro allentato.
- Il display mostra solo `BT: in attesa` se il Bluetooth è scollegato; se è
  collegato mostra `ACCESO`/`SPENTO` in grande e `MIDI <n>` in piccolo (se
  acceso).
