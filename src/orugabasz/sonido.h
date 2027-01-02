#pragma once
#include <Arduino.h>

// Buzzer activo YL-44 en D6 (LOW = suena). Los 5 sonidos del crawler, sin delay.

#define BUZZER 21

enum Tono : uint8_t { S_CORTO, S_DOBLE, S_TRIPLE, S_LARGO, S_ESPECIAL };

class Sonido {
public:
  void iniciar() {
    digitalWrite(BUZZER, HIGH);
    pinMode(BUZZER, OUTPUT);
  }

  // Si ya suena algo, se ignora (como en el crawler)
  void tocar(Tono t) {
    // ms: suena, calla, suena... hasta 0
    static const uint16_t PATRONES[5][8] = {
      {200}, {150, 100, 150}, {120, 80, 120, 80, 120}, {800}, {100, 50, 400, 50, 100, 50, 100}
    };
    if (patron) return;
    patron = PATRONES[t];
    tramo = 0;
    inicio = millis();
    digitalWrite(BUZZER, LOW);
  }

  void actualizar() {
    if (!patron || millis() - inicio < patron[tramo]) return;
    inicio = millis();
    tramo++;
    if (!patron[tramo]) patron = nullptr;
    digitalWrite(BUZZER, patron && tramo % 2 == 0 ? LOW : HIGH);
  }

private:
  const uint16_t *patron = nullptr;
  uint8_t tramo = 0;
  uint32_t inicio = 0;
};
