#pragma once
#include "lienzo.h"
#include "mind_protocolo.h"

// Pantallas del reloj. Solo dibujan el Modelo y dicen que boton se toco;
// quien actua es main.cpp.

enum Pantalla : uint8_t {
  P_MENTE, P_ONDAS, P_INDICES, P_SESION, P_SENAL, P_ROBOT, P_AJUSTES,
  NUM_PAGINAS,
  P_MENU = NUM_PAGINAS
};

enum Accion : uint8_t {
  A_NADA, A_MENU, A_ANTERIOR, A_SIGUIENTE, A_IR,  // A_IR + n.º de Pantalla
  A_SESION = A_IR + NUM_PAGINAS,
  A_ROBOT_ON, A_ROBOT_OFF,
  A_UMBRAL_MENOS, A_UMBRAL_MAS, A_BRILLO_MENOS, A_BRILLO_MAS
};

enum Enlace : uint8_t {
  E_SIN_PUENTE,     // no llegan mensajes del ESP32
  E_BUSCANDO,       // el ESP32 busca la diadema
  E_SIN_CONTACTO,   // conectada pero no toca la frente
  E_SENAL_MALA,
  E_CALCULANDO,     // buena senal, aun sin atencion ni meditacion
  E_LISTO
};

#define HISTORIA 60   // segundos de la grafica

struct Sesion {
  bool     activa;
  bool     hayResumen;     // ya se hizo una sesion
  uint32_t segundos;
  uint32_t muestras;       // segundos con senal util
  uint32_t sumaAtencion, sumaMeditacion;
  uint32_t enCoherencia;   // segundos
  uint16_t coherencias;
  uint32_t racha, mejorRacha;
};

struct Modelo {
  Pantalla pantalla;
  Enlace   enlace;
  MsgMind  mind;
  float    atencion, meditacion;       // valores animados
  float    bandas[NUM_BANDAS];         // fraccion 0..1 suavizada
  float    fatiga, carga, meditCalc;   // suavizados
  bool     hayBandas;
  uint8_t  histAtencion[HISTORIA], histMeditacion[HISTORIA];
  uint8_t  nHist;
  bool     coherencia;
  Sesion   sesion;
  uint8_t  umbral, brillo;             // brillo en %
  int8_t   bateria;                    // % del reloj, -1 sin bateria
  bool     cargando;
  bool     robotOn, robotResponde;
  char     robotTexto[28];
  int16_t  dedoX, dedoY;               // -1 si no hay dedo
};

void   dibujar(Lienzo &l, const Modelo &m);
Accion tocar(const Modelo &m, int x, int y);
