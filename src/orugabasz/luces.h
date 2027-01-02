#pragma once
#include <Adafruit_NeoPixel.h>
#include "oruga_protocolo.h"

// Tira WS2812B del techo. Delante (0 a 7, de izquierda a derecha) van los
// indicadores que tenia el crawler; atras, 10 a 13 respiran en movimiento.

#define LEDS_PIN      20   // D7, tira alimentada con 5 V del buck
#define NUM_LEDS      16
#define BRILLO        40   // de 255 (limita la corriente)
#define RESP_PRIMERO  10
#define RESP_CANTIDAD 4
#define RESP_MS       30
#define PARPADEO_MS   500

enum Indicador : uint8_t { I_A, I_B, I_REPETIR, I_1, I_2, I_3, I_DISTANCIA, I_GRADOS, NUM_INDICADORES };

class Luces {
public:
  void iniciar() {
    tira.begin();
    tira.setBrightness(BRILLO);
    tira.show();
  }

  void poner(uint8_t i, uint32_t c, bool parpadea = false) {
    color[i] = c;
    parpadeo[i] = parpadea;
    cambio = true;
  }

  // Mismo significado que en el crawler: azul parpadea = en curso,
  // verde = hecho o SI, rojo = NO
  void etapa(uint8_t luz) {
    switch (luz) {
      case L_DETENIDO:
        for (int i = I_A; i <= I_3; i++) poner(i, 0);
        break;
      case L_REPETIR:
        for (int i = I_A; i <= I_3; i++) poner(i, 0);
        poner(I_REPETIR, AZUL, true);
        poner(I_A, AZUL, true);
        break;
      case L_REPITE_SI:  poner(I_REPETIR, VERDE); break;
      case L_REPITE_NO:  poner(I_REPETIR, ROJO); break;
      case L_PREGUNTA_1:
        poner(I_2, 0);
        poner(I_3, 0);
        pregunta(I_1);
        break;
      case L_PREGUNTA_2: pregunta(I_2); break;
      case L_PREGUNTA_3: pregunta(I_3); break;
      case L_FIN_A:      poner(I_A, VERDE); poner(I_B, AZUL, true); break;
      case L_FIN_B:      poner(I_B, VERDE); break;
      case L_1_SI:       poner(I_1, VERDE); break;
      case L_1_NO:       poner(I_1, ROJO); break;
      case L_2_SI:       poner(I_2, VERDE); break;
      case L_2_NO:       poner(I_2, ROJO); break;
      case L_3_SI:       poner(I_3, VERDE); break;
      case L_3_NO:       poner(I_3, ROJO); break;
    }
  }

  // Verde = valor largo, azul = corto
  void ajustes(bool distanciaLarga, bool giroGrande) {
    poner(I_DISTANCIA, distanciaLarga ? VERDE : AZUL);
    poner(I_GRADOS, giroGrande ? VERDE : AZUL);
  }

  void actualizar(bool moviendo) {
    uint32_t ahora = millis();
    if (ahora - tParpadeo >= PARPADEO_MS) {
      tParpadeo = ahora;
      fase = !fase;
      for (int i = 0; i < NUM_INDICADORES; i++) cambio |= parpadeo[i];
    }
    if (moviendo && ahora - tResp >= RESP_MS) {
      tResp = ahora;
      resp += paso;
      if (resp >= 255) { resp = 255; paso = -5; }
      if (resp <= 0) { resp = 0; paso = 5; }
      cambio = true;
    } else if (!moviendo && resp) {
      resp = 0;
      paso = 5;
      cambio = true;
    }
    if (!cambio) return;
    cambio = false;
    for (int i = 0; i < NUM_INDICADORES; i++)
      tira.setPixelColor(i, parpadeo[i] && !fase ? 0 : color[i]);
    tira.fill(tira.Color(0, 0, resp), RESP_PRIMERO, RESP_CANTIDAD);
    tira.show();
  }

private:
  static const uint32_t ROJO = 0xFF0000, VERDE = 0x00FF00, AZUL = 0x0000FF;
  Adafruit_NeoPixel tira{NUM_LEDS, LEDS_PIN, NEO_GRB + NEO_KHZ800};
  uint32_t color[NUM_INDICADORES] = {}, tParpadeo = 0, tResp = 0;
  bool parpadeo[NUM_INDICADORES] = {}, fase = true, cambio = true;
  int resp = 0, paso = 5;

  void pregunta(uint8_t i) {
    poner(I_B, 0);
    poner(I_A, AZUL, true);
    poner(i, AZUL, true);
  }
};
