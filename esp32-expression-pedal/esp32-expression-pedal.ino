// Pedale di espressione BLE MIDI con ESP32 e display OLED 0,96" I2C
// Librerie (Gestione librerie di Arduino IDE):
//   - "ESP32-BLE-MIDI" di max22-
//   - "U8g2" di olikraus
//
// Collegamenti (ESP32 DevKit classico):
//   potenziometro estremo 1 -> 3V3
//   potenziometro estremo 2 -> GND
//   potenziometro cursore   -> GPIO34
//   consigliato: condensatore da 100 nF tra GPIO34 e GND
//   display OLED: GND -> GND, VCC -> 3V3, SDA -> GPIO21, SCL -> GPIO22

#include <BLEMidi.h>
#include <U8g2lib.h>
#include <Wire.h>

// Se lo schermo resta nero o l'immagine e' spostata, il controller potrebbe
// essere un SH1106: sostituisci la riga sotto con
// U8G2_SH1106_128X64_NONAME_F_HW_I2C display(U8G2_R0, U8X8_PIN_NONE);
U8G2_SSD1306_128X64_NONAME_F_HW_I2C display(U8G2_R0, U8X8_PIN_NONE);

const int PIN_PEDALE = 34;      // ADC1, solo ingresso
const int MIDI_CHANNEL = 0;     // canale 1 (la libreria conta da 0)
const int MIDI_CC = 11;         // CC 11 = Expression
const int MIDI_CC_WAH = 20;     // CC per accendere/spegnere il wah (parametro "Wah Bypass" di AmpliTube)
// In AmpliTube "Wah Bypass" e' invertito rispetto allo stato del wah:
// 0 = non bypassato (wah acceso), 127 = bypassato (wah spento).
const int VALORE_WAH_ON = 0;
const int VALORE_WAH_OFF = 127;
const unsigned long TEMPO_ZERO_WAH = 1000; // ms a fondo corsa prima di spegnere
const int SOGLIA_FONDO = 1;     // valore MIDI considerato fondo corsa

// Calibrazione: leggi min e max sul display muovendo il pedale
// tutto su e tutto giu, poi scrivili qui
int ADC_MIN = 0;
int ADC_MAX = 3825;
const bool INVERTI = false;     // true se il pedale funziona al contrario

float filtrato = 0;
int ultimoValore = -1;
int valore = 0;
int minLetto = 4095;
int maxLetto = 0;
unsigned long ultimoDisegno = 0;

// Stato del wah: si spegne dopo >1 s a fondo corsa e si riaccende appena
// il pedale esce dal fondo corsa (auto-engage)
bool wahAttivo = true;
bool inviatoStatoWah = false;
bool inZero = false;
bool zeroGiaTrig = false;
unsigned long inizioZero = 0;
// Gestione connessione: rinvia lo stato del wah poco dopo il collegamento
// (il primo messaggio inviato subito alla connessione puo' andare perso
// perche' il Mac non ha ancora sottoscritto le notifiche MIDI).
bool connessoPrec = false;
bool reinvioStatoWah = false;
unsigned long oraConnessione = 0;

void disegna(bool connesso) {
  char buf[16];
  display.clearBuffer();

  display.setFont(u8g2_font_6x10_tf);
  display.drawStr(0, 9, connesso ? "BT: connesso" : "BT: in attesa");
  display.drawStr(82, 9, wahAttivo ? "WAH ON" : "WAH OFF");

  display.setFont(u8g2_font_logisoso24_tn);
  snprintf(buf, sizeof(buf), "%d", valore);
  display.drawStr(0, 46, buf);

  display.setFont(u8g2_font_6x10_tf);
  snprintf(buf, sizeof(buf), "raw %d", (int)filtrato);
  display.drawStr(70, 24, buf);
  snprintf(buf, sizeof(buf), "min %d", minLetto);
  display.drawStr(70, 35, buf);
  snprintf(buf, sizeof(buf), "max %d", maxLetto);
  display.drawStr(70, 46, buf);

  display.drawFrame(0, 52, 128, 12);
  display.drawBox(2, 54, map(valore, 0, 127, 0, 124), 8);

  display.sendBuffer();
}

void setup() {
  analogReadResolution(12);
  analogSetPinAttenuation(PIN_PEDALE, ADC_11db);
  filtrato = analogRead(PIN_PEDALE);

  display.begin();
  display.setBusClock(400000);

  BLEMidiServer.begin("Pedale Expr");
}

void loop() {
  // Media mobile esponenziale per eliminare il tremolio
  int grezzo = analogRead(PIN_PEDALE);
  filtrato = filtrato * 0.85f + grezzo * 0.15f;

  int f = (int)filtrato;
  if (f < minLetto) minLetto = f;
  if (f > maxLetto) maxLetto = f;

  if (ADC_MAX > ADC_MIN) {
    valore = map(f, ADC_MIN, ADC_MAX, 0, 127);
  } else {
    // Evita la divisione per zero di map() se la calibrazione non e' valida
    valore = 0;
  }
  valore = constrain(valore, 0, 127);
  if (INVERTI) valore = 127 - valore;
  // Aggancia a 0 i valori minimi: evita che il rumore dell'ADC a fondo corsa
  // invii CC 11 a raffica (0/1), cosa che confonde il MIDI Learn di AmpliTube
  if (valore <= SOGLIA_FONDO) valore = 0;

  bool connesso = BLEMidiServer.isConnected();
  unsigned long ora = millis();
  if (connesso && !connessoPrec) {
    oraConnessione = ora;
    reinvioStatoWah = true;
  }
  connessoPrec = connesso;

  // Auto-engage del wah: appena il pedale esce dal fondo corsa (valore > 0)
  // invia SEMPRE CC20 = ON (0), anche se lo stato interno e' gia' ON: cosi'
  // il ricevitore non resta disallineato se ha perso un messaggio.
  // Restando a fondo corsa per piu' di 1 secondo invia CC20 = OFF (127).
  if (valore > 0) {
    bool uscitaDaZero = inZero;
    inZero = false;
    zeroGiaTrig = false;
    if (!wahAttivo || uscitaDaZero) {
      wahAttivo = true;
      if (connesso) {
        BLEMidiServer.controlChange(MIDI_CHANNEL, MIDI_CC_WAH, VALORE_WAH_ON);
        inviatoStatoWah = true;
        // Lascia il tempo al BLE di trasmettere prima del prossimo CC11
        delay(10);
      }
    }
  } else {
    if (!inZero) {
      inZero = true;
      inizioZero = ora;
      zeroGiaTrig = false;
    } else if (!zeroGiaTrig && ora - inizioZero >= TEMPO_ZERO_WAH) {
      zeroGiaTrig = true;
      if (wahAttivo) {
        wahAttivo = false;
        if (connesso) {
          BLEMidiServer.controlChange(MIDI_CHANNEL, MIDI_CC_WAH, VALORE_WAH_OFF);
          inviatoStatoWah = true;
          delay(10);
        }
      }
    }
  }

  if (!connesso) {
    // Alla riconnessione rimanda subito il valore corrente e lo stato del wah
    ultimoValore = -1;
    inviatoStatoWah = false;
  } else {
    if (valore != ultimoValore) {
      BLEMidiServer.controlChange(MIDI_CHANNEL, MIDI_CC, valore);
      ultimoValore = valore;
    }
    if (!inviatoStatoWah) {
      BLEMidiServer.controlChange(MIDI_CHANNEL, MIDI_CC_WAH, wahAttivo ? VALORE_WAH_ON : VALORE_WAH_OFF);
      inviatoStatoWah = true;
      delay(10);
    }
    // Rinvia stato e posizione 500 ms dopo la connessione, quando le
    // notifiche BLE MIDI sono sicuramente attive sul lato Mac.
    if (reinvioStatoWah && ora - oraConnessione > 500) {
      BLEMidiServer.controlChange(MIDI_CHANNEL, MIDI_CC_WAH, wahAttivo ? VALORE_WAH_ON : VALORE_WAH_OFF);
      delay(10);
      BLEMidiServer.controlChange(MIDI_CHANNEL, MIDI_CC, valore);
      ultimoValore = valore;
      inviatoStatoWah = true;
      reinvioStatoWah = false;
    }
  }

  // Il display si aggiorna ogni 60 ms per non rallentare l'invio MIDI
  if (ora - ultimoDisegno > 60) {
    disegna(connesso);
    ultimoDisegno = ora;
  }

  delay(5);
}
