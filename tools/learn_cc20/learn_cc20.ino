// Sketch temporaneo: invia solo CC 20 (nessun CC 11) per il MIDI Learn del bypass
#include <BLEMidi.h>

void setup() {
  Serial.begin(115200);
  delay(300);
  BLEMidiServer.begin("Pedale Expr");
  Serial.println("BLE avviato (learn CC20)");
}

void loop() {
  static unsigned long ultimo = 0;
  static int stato = 0;
  if (BLEMidiServer.isConnected() && millis() - ultimo > 1500) {
    ultimo = millis();
    stato = !stato;
    uint8_t v = stato ? 127 : 0;
    BLEMidiServer.controlChange(0, 20, v);
    Serial.printf("Inviato CC20 = %d\n", v);
  }
  delay(10);
}
