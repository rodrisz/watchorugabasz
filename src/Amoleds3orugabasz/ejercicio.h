#pragma once
#include <math.h>
#include <stdint.h>
#include "oruga_protocolo.h"

/*
 * La maquina de estados de 01_Maszter (semaforo), sin depender del hardware.
 *
 * Cada pregunta mide la meditacion en dos estados mentales, A y B.
 * Promedio A > promedio B = SI; si no, NO.
 *   Repetir?   SI = repite la ultima orden y termina
 *   1, 2 y 3   SI suma 1, 2 y 4: el total (0..7) es la orden del robot
 */

#define ESPERA_MS        7000   // prepararse
#define ESPERA_RESULT_MS 2000
#define MUESTRAS_MIN     3
#define MUESTRAS_MAX     60

enum Fase : uint8_t {
  EJ_PARADO, EJ_INICIO, EJ_PREPARA_A, EJ_MIDE_A, EJ_PREPARA_B, EJ_MIDE_B,
  EJ_RESULTADO, EJ_ENTRE, EJ_FIN
};

enum Respuesta : uint8_t { SIN_RESPUESTA, RESP_SI, RESP_NO };

struct Estadistica {
  uint32_t n = 0;
  float media = 0, m2 = 0;
  void agregar(float v) { n++; float d = v - media; media += d / n; m2 += d * (v - media); }
  float desviacion() const { return n ? sqrtf(m2 / n) : 0; }
};

class Ejercicio {
public:
  Fase fase = EJ_PARADO;
  uint8_t pregunta = 0;                 // 0 = repetir, 1..3
  Respuesta respuestas[4] = {};
  uint8_t muestras = 7;                 // por estado mental
  Estadistica a, b;                     // de la pregunta actual
  Estadistica restas, positivas, negativas;  // de todas las preguntas
  float sumaAbs = 0;
  uint8_t ultimaOrden = O_NADA;         // la que se repite
  uint32_t restanteMs = 0, esperaMs = ESPERA_MS;
  uint16_t rondas = 0;

  // Lo que hay que mandar al robot; quien lo manda lo vuelve a dejar vacio
  uint8_t luz = SIN_LUZ, orden = O_NADA;

  bool activo() const { return fase != EJ_PARADO && fase != EJ_FIN; }
  bool midiendo() const { return fase == EJ_MIDE_A || fase == EJ_MIDE_B; }

  void iniciar(uint32_t ahora) {
    for (int i = 0; i < 4; i++) respuestas[i] = SIN_RESPUESTA;
    a = b = Estadistica();
    // La primera vez no hay nada que repetir: se empieza por la pregunta 1
    pregunta = ultimaOrden == O_NADA ? 1 : 0;
    pasar(EJ_INICIO, ESPERA_MS, ahora);
  }

  void detener() { fase = EJ_PARADO; luz = L_DETENIDO; }

  // Una lectura nueva y valida de la meditacion
  void muestra(uint8_t meditacion, uint32_t ahora) {
    if (!midiendo()) return;
    Estadistica &e = fase == EJ_MIDE_A ? a : b;
    e.agregar(meditacion);
    if (e.n < muestras) return;
    if (fase == EJ_MIDE_A) {
      luz = L_FIN_A;
      pasar(EJ_PREPARA_B, ESPERA_MS, ahora);
    } else {
      luz = L_FIN_B;
      pasar(EJ_RESULTADO, ESPERA_RESULT_MS, ahora);
    }
  }

  void paso(bool robotQuieto, uint32_t ahora) {
    if (!activo() || midiendo()) return;
    uint32_t t = ahora - desde;
    restanteMs = t >= esperaMs ? 0 : esperaMs - t;
    if (restanteMs) return;
    switch (fase) {
      case EJ_INICIO: {
        if (!robotQuieto) return;
        static const uint8_t LUZ[4] = {L_REPETIR, L_PREGUNTA_1, L_PREGUNTA_2, L_PREGUNTA_3};
        luz = LUZ[pregunta];
        a = b = Estadistica();
        pasar(EJ_PREPARA_A, ESPERA_MS, ahora);
        break;
      }
      case EJ_PREPARA_A: fase = EJ_MIDE_A; break;
      case EJ_PREPARA_B: fase = EJ_MIDE_B; break;
      case EJ_RESULTADO: resultado(ahora); break;
      case EJ_ENTRE:
        pregunta++;
        pasar(EJ_INICIO, 0, ahora);
        break;
      default: break;
    }
  }

private:
  uint32_t desde = 0;

  void pasar(Fase f, uint32_t espera, uint32_t ahora) {
    fase = f;
    desde = ahora;
    esperaMs = restanteMs = espera;
  }

  void resultado(uint32_t ahora) {
    float resta = a.media - b.media;
    bool si = resta > 0;
    restas.agregar(resta);
    sumaAbs += fabsf(resta);
    (si ? positivas : negativas).agregar(resta);
    respuestas[pregunta] = si ? RESP_SI : RESP_NO;

    static const uint8_t LUZ_SI[4] = {L_REPITE_SI, L_1_SI, L_2_SI, L_3_SI};
    static const uint8_t LUZ_NO[4] = {L_REPITE_NO, L_1_NO, L_2_NO, L_3_NO};
    luz = si ? LUZ_SI[pregunta] : LUZ_NO[pregunta];

    if (pregunta == 0 && si) {
      terminar();
    } else if (pregunta == 3) {
      ultimaOrden = 0;
      for (int i = 0; i < 3; i++)
        if (respuestas[i + 1] == RESP_SI) ultimaOrden |= 1 << i;
      terminar();
    } else {
      pasar(EJ_ENTRE, ESPERA_MS, ahora);
    }
  }

  void terminar() {
    orden = ultimaOrden;
    rondas++;
    fase = EJ_FIN;
  }
};
