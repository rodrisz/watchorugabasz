#pragma once
#include <math.h>
#include <stdint.h>
#include "oruga_protocolo.h"

/*
 * Control de un movimiento corto con dos orugas. No depende del hardware:
 * recibe los mm recorridos y calcula el PWM de cada motor.
 *
 * Las dos orugas siguen una misma referencia que avanza de 0 al final, cada una
 * en proporcion a su distancia: arrancan y terminan a la vez. Si una se atrasa,
 * la referencia la espera.
 */

enum Lado : uint8_t { IZQ, DER };

const float TRACK_MM      = 87.0f;    // entre centros de orugas
const float FACTOR_GIRO   = 1.0f;     // subirlo si en el suelo gira menos de lo pedido
const float VELOCIDAD     = 20.0f;    // mm/s de la oruga que mas recorre (como el crawler)
const float ACELERACION   = 30.0f;    // mm/s2
const float PWM_MAXIMO    = 182.0f;   // 6 V con la bateria a 8.4 V
const float PWM_BASE      = 12.0f;    // medido: PWM 60 = 15.6 mm/s, 120 = 35 mm/s
const float PWM_POR_MMS   = 3.1f;
const float KP            = 10.0f;    // PWM por mm de atraso
const float KI            = 15.0f;
const float ATRASO_MAX    = 8.0f;     // mm
const float TOLERANCIA    = 0.5f;     // mm
const float PWM_FUERTE    = 120.0f;   // con este PWM la oruga tiene que girar
const uint32_t SIN_PULSOS_MS = 1000;

class Movimiento {
public:
  float pwm[2] = {0, 0};
  bool  atras[2] = {false, false};
  EstadoRobot estado = R_QUIETO;

  // Distancia de cada oruga en mm; negativa = hacia atras
  void iniciar(float izq, float der, uint32_t ahora) {
    const float d[2] = {izq, der};
    for (int i = 0; i < 2; i++) {
      atras[i] = d[i] < 0;
      meta[i] = fabsf(d[i]);
      integral[i] = pwm[i] = anterior[i] = 0;
      tFuerte[i] = ahora;
    }
    largo = fmaxf(meta[IZQ], meta[DER]);
    avance = vel = 0;
    tPaso = tInicio = ahora;
    limite = 5000 + (uint32_t)(largo / VELOCIDAD * 2000);
    estado = R_MOVIENDO;
  }

  void parar(EstadoRobot e = R_QUIETO) {
    pwm[IZQ] = pwm[DER] = 0;
    estado = e;
  }

  // Llamar cada ~20 ms con los mm recorridos desde iniciar()
  void paso(float mmIzq, float mmDer, uint32_t ahora) {
    if (estado != R_MOVIENDO) return;
    const float pos[2] = {mmIzq, mmDer};
    float dt = (ahora - tPaso) / 1000.0f;
    if (dt <= 0) return;
    if (dt > 0.1f) dt = 0.1f;
    tPaso = ahora;

    float atraso = 0;
    for (int i = 0; i < 2; i++) atraso = fmaxf(atraso, meta[i] * avance / largo - pos[i]);
    if (atraso < ATRASO_MAX) {
      float frenado = sqrtf(2 * ACELERACION * (largo - avance)) + 1;
      vel = fminf(fminf(vel + ACELERACION * dt, VELOCIDAD), frenado);
      avance = fminf(avance + vel * dt, largo);
    } else {
      vel = 0;
    }

    bool listo = true;
    for (int i = 0; i < 2; i++) {
      if (pos[i] >= meta[i] - TOLERANCIA) { pwm[i] = 0; tFuerte[i] = ahora; continue; }
      listo = false;
      float error = meta[i] * avance / largo - pos[i];
      integral[i] = limitar(integral[i] + KI * error * dt, 0, PWM_MAXIMO);
      float v = vel * meta[i] / largo;
      pwm[i] = limitar(PWM_BASE + PWM_POR_MMS * v + KP * error + integral[i], 0, PWM_MAXIMO);

      if (pos[i] > anterior[i] || pwm[i] < PWM_FUERTE) tFuerte[i] = ahora;
      anterior[i] = pos[i];
      if (ahora - tFuerte[i] >= SIN_PULSOS_MS) {
        parar(i == IZQ ? R_SIN_PULSOS_IZQ : R_SIN_PULSOS_DER);
        return;
      }
    }
    if (listo) parar();
    else if (ahora - tInicio > limite) parar(R_TARDO);
  }

private:
  float meta[2], integral[2], anterior[2];
  float largo = 0, avance = 0, vel = 0;
  uint32_t tPaso = 0, tInicio = 0, limite = 0, tFuerte[2];

  static float limitar(float v, float a, float b) { return v < a ? a : v > b ? b : v; }
};

// Distancia de cada oruga para las ordenes 0..7. Los giros son curvas, como en
// el crawler: el centro del robot avanza "mm" mientras gira "grados".
inline bool distancias(uint8_t orden, float mm, float grados, float &izq, float &der) {
  float extra = TRACK_MM / 2 * grados * 0.01745329f * FACTOR_GIRO;
  switch (orden) {
    case O_ADELANTE: izq = der = mm; break;
    case O_ATRAS:    izq = der = -mm; break;
    case O_ADE_IZQ:  izq = mm - extra; der = mm + extra; break;
    case O_ADE_DER:  izq = mm + extra; der = mm - extra; break;
    case O_ATR_IZQ:  izq = -(mm - extra); der = -(mm + extra); break;
    case O_ATR_DER:  izq = -(mm + extra); der = -(mm - extra); break;
    default: return false;
  }
  return true;
}
