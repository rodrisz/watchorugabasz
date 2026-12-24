#include <Arduino.h>

/*
 * test_encoder — cuenta los pulsos por vuelta de polea del GA12-N20.
 * XIAO ESP32-C3 + DRV8835 (PHASE/ENABLE), motor derecho o izquierdo.
 *
 * Uso (Serial Monitor 115200, robot levantado):
 *   1. Envia 'd' (derecho) o 'i' (izquierdo) para elegir el motor.
 *      Solo se puede cambiar con el motor detenido.
 *   2. Marca un punto en la polea y alinealo con una referencia.
 *   3. Envia 's' para arrancar.
 *   4. Envia 's' otra vez cuando la marca complete 1 vuelta.
 *   5. Pulsos por vuelta = total.
 */

// Motor derecho: canal A del DRV8835
#define DER_PWM    2   // AENBL (D0)
#define DER_PHASE  3   // APHASE (D1)
#define DER_HALL   6   // D4: senal del encoder (cable verde, via LV1)

// Motor izquierdo: canal B del DRV8835
#define IZQ_PWM    4   // BENBL (D2)
#define IZQ_PHASE  5   // BPHASE (D3)
#define IZQ_HALL   7   // D5: senal del encoder (cable verde, via LV2)

#define CANAL_DER  0
#define CANAL_IZQ  1

//#define PWM_PRUEBA 120  // maximo permitido: 182
#define PWM_PRUEBA 40  // maximo permitido: 182

struct Motor {
  const char* nombre;
  uint8_t pwm;
  uint8_t phase;
  uint8_t hall;
  uint8_t canal;
};

const Motor MOTOR_DER = {"derecho",   DER_PWM, DER_PHASE, DER_HALL, CANAL_DER};
const Motor MOTOR_IZQ = {"izquierdo", IZQ_PWM, IZQ_PHASE, IZQ_HALL, CANAL_IZQ};

const Motor* activo = &MOTOR_IZQ;   // motor seleccionado

volatile uint32_t pulsosDer = 0;
volatile uint32_t pulsosIzq = 0;
bool girando = false;

void IRAM_ATTR contarPulsoDer() { pulsosDer++; }
void IRAM_ATTR contarPulsoIzq() { pulsosIzq++; }

uint32_t leerPulsos() {
  return (activo == &MOTOR_DER) ? pulsosDer : pulsosIzq;
}

void borrarPulsos() {
  if (activo == &MOTOR_DER) pulsosDer = 0;
  else pulsosIzq = 0;
}

void iniciarMotor(const Motor& m, void (*isr)()) {
  ledcSetup(m.canal, 20000, 8);
  ledcAttachPin(m.pwm, m.canal);
  ledcWrite(m.canal, 0);

  pinMode(m.phase, OUTPUT);
  digitalWrite(m.phase, LOW);

  pinMode(m.hall, INPUT_PULLUP);
  attachInterrupt(digitalPinToInterrupt(m.hall), isr, RISING);
}

void setup() {
  iniciarMotor(MOTOR_DER, contarPulsoDer);
  iniciarMotor(MOTOR_IZQ, contarPulsoIzq);

  Serial.begin(115200);
  Serial.printf("Motor activo: %s. Envia 'd' o 'i' para cambiar, 's' para arrancar.\n",
                activo->nombre);
}

void loop() {
  if (Serial.available()) {
    char c = Serial.read();

    if (c == 'd' || c == 'i') {
      if (girando) {
        Serial.println("Detén el motor con 's' antes de cambiar.");
      } else {
        activo = (c == 'd') ? &MOTOR_DER : &MOTOR_IZQ;
        Serial.printf("Motor activo: %s\n", activo->nombre);
      }
    } else if (c == 's') {
      girando = !girando;
      if (girando) {
        borrarPulsos();
        ledcWrite(activo->canal, PWM_PRUEBA);
        Serial.printf("Girando motor %s. Envia 's' al completar 1 vuelta.\n",
                      activo->nombre);
      } else {
        ledcWrite(activo->canal, 0);
        delay(200);  // deja que el motor se detenga
        Serial.printf("Motor %s: total %lu pulsos en 1 vuelta\n",
                      activo->nombre, (unsigned long)leerPulsos());
      }
    }
  }

  static uint32_t ultimo = 0;
  if (girando && millis() - ultimo >= 1000) {
    ultimo = millis();
    Serial.printf("pulsos: %lu\n", (unsigned long)leerPulsos());
  }
}
