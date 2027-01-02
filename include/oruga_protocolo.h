#pragma once
#include <stdint.h>

/*
 * Mensajes ESP-NOW entre Amoleds3orugabasz (reloj) y orugabasz (robot).
 * Los dos programas usan este archivo: si cambia, hay que volver a subir ambos.
 */

#define MARCA_ORDEN    0xC1
#define MARCA_ESTADO   0xC2
#define VERSION_ORUGA  1
#define SIN_LUZ        0     // la orden no cambia las luces

// 0..7 son los mismos numeros que usaba el Maszter con el crawler:
// respuesta 1 = 1, respuesta 2 = 2, respuesta 3 = 4
enum Orden : uint8_t {
  O_ATRAS = 0, O_ADE_IZQ = 1, O_GRADOS = 2, O_ADE_DER = 3,
  O_ATR_IZQ = 4, O_DISTANCIA = 5, O_ATR_DER = 6, O_ADELANTE = 7,
  O_PARAR = 10,
  O_PROBAR_IZQ, O_PROBAR_DER,      // mueve una sola oruga hacia delante
  O_INVERTIR_IZQ, O_INVERTIR_DER,  // cambia su sentido y lo guarda en el robot
  O_NADA = 255                     // solo luces
};

// Codigos de etapa del Maszter (los mismos del crawler y la Nextion)
enum Luz : uint8_t {
  L_DETENIDO = 1,   // nuevo: apaga los indicadores del ejercicio
  L_PREGUNTA_1 = 11, L_FIN_A = 13, L_FIN_B = 15, L_PREGUNTA_2 = 21,
  L_REPITE_SI = 27, L_REPITE_NO = 28, L_1_SI = 29, L_1_NO = 30,
  L_PREGUNTA_3 = 31, L_REPETIR = 32, L_2_SI = 33, L_2_NO = 34, L_3_SI = 35, L_3_NO = 36
};

enum EstadoRobot : uint8_t {
  R_QUIETO, R_MOVIENDO,
  R_SIN_PULSOS_IZQ, R_SIN_PULSOS_DER,  // se detuvo: la oruga no giraba
  R_TARDO                              // se detuvo: no llego a tiempo
};

typedef struct __attribute__((packed)) {
  uint8_t  marca, version;
  uint32_t seq;          // el robot ignora una orden repetida
  uint8_t  orden;        // Orden
  uint8_t  luz;          // Luz o SIN_LUZ
} MsgOrden;

typedef struct __attribute__((packed)) {
  uint8_t  marca, version;
  uint32_t eco;          // seq de la ultima orden atendida
  uint8_t  estado;       // EstadoRobot
  uint8_t  avanceCm;     // distancia elegida
  uint8_t  giroGrados;   // giro elegido
  uint8_t  invertidos;   // bit 0 izquierda, bit 1 derecha
  uint16_t pulsosIzq, pulsosDer;  // del ultimo movimiento
} MsgEstado;
