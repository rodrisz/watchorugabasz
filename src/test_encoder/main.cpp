#include <Arduino.h>

/*
 * test_encoder — cuenta los pulsos por vuelta de polea del GA12-N20.
 * XIAO ESP32-C3 + DRV8835 (PHASE/ENABLE), solo motor derecho.
 *
 * Uso (Serial Monitor 115200, robot levantado):
 *   1. Marca un punto en la polea y alinealo con una referencia.
 *   2. Envia 's' para arrancar.
 *   3. Envia 's' otra vez cuando la marca complete 1 vuelta.
 *   4. Pulsos por vuelta = total.
 */

#define PIN_PWM    2   // AENBL
#define PIN_PHASE  3   // APHASE
#define PIN_HALL   6   // senal del encoder (cable verde)

#define PWM_CANAL  0
//#define PWM_PRUEBA 120  // maximo permitido: 182
#define PWM_PRUEBA 35  // maximo permitido: 182

volatile uint32_t pulsos = 0;
bool girando = false;

void IRAM_ATTR contarPulso() {
  pulsos++;
}

void setup() {
  ledcSetup(PWM_CANAL, 20000, 8);
  ledcAttachPin(PIN_PWM, PWM_CANAL);
  ledcWrite(PWM_CANAL, 0);

  pinMode(PIN_PHASE, OUTPUT);
  digitalWrite(PIN_PHASE, LOW);

  pinMode(PIN_HALL, INPUT_PULLUP);
  attachInterrupt(digitalPinToInterrupt(PIN_HALL), contarPulso, RISING);

  Serial.begin(115200);
}

void loop() {
  if (Serial.available() && Serial.read() == 's') {
    girando = !girando;
    if (girando) {
      pulsos = 0;
      ledcWrite(PWM_CANAL, PWM_PRUEBA);
      Serial.println("Girando. Envia 's' al completar 1 vuelta.");
    } else {
      ledcWrite(PWM_CANAL, 0);
      delay(200);  // deja que el motor se detenga
      Serial.printf("Total: %lu pulsos en 1 vuelta\n",
                    (unsigned long)pulsos);
    }
  }

  static uint32_t ultimo = 0;
  if (girando && millis() - ultimo >= 1000) {
    ultimo = millis();
    Serial.printf("pulsos: %lu\n", (unsigned long)pulsos);
  }
}
