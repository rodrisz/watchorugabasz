#pragma once
#include <stdint.h>

/*
 * Mensaje ESP-NOW de Mindneurogabasz (ESP32-WROOM-32, lee el MindWave)
 * hacia Amoleds3orugabasz (reloj AMOLED). Los dos programas usan este archivo:
 * si cambia, hay que volver a subir ambos.
 */

#define MARCA_MIND        0xD1
#define VERSION_MIND      1
#define BATERIA_SIN_DATO  0xFF   // la diadema no informa de su bateria

enum EstadoBT : uint8_t { BT_BUSCANDO = 0, BT_CONECTADO = 1 };

enum Banda : uint8_t {
  DELTA, THETA, ALFA_BAJA, ALFA_ALTA, BETA_BAJA, BETA_ALTA, GAMMA_BAJA, GAMMA_MEDIA,
  NUM_BANDAS
};

typedef struct __attribute__((packed)) {
  uint8_t  marca;
  uint8_t  version;
  uint32_t seq;            // sube con cada envio
  uint32_t muestra;        // sube con cada lectura nueva de la diadema (~1 por segundo)
  uint8_t  bt;             // EstadoBT
  uint8_t  malaSenal;      // 0 = buena, 200 = sin contacto
  uint8_t  atencion;       // 0..100 (0 = aun sin calcular)
  uint8_t  meditacion;     // 0..100 (0 = aun sin calcular)
  uint8_t  bateria;        // 0..100 % o BATERIA_SIN_DATO
  uint8_t  parpadeo;       // intensidad del ultimo parpadeo
  uint16_t parpadeos;      // parpadeos desde que se conecto
  uint8_t  meditCalc;      // 1..100, 0 = sin dato
  uint16_t fatiga100;      // IFN x 100
  uint16_t carga100;       // RC x 100
  uint32_t bandas[NUM_BANDAS];
  uint32_t errores;        // checksums erroneos desde que se conecto
} MsgMind;
