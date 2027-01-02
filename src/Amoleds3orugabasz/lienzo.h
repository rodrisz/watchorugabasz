#pragma once
#include <stdint.h>

// Dibujo con bordes suavizados sobre una imagen RGB565 en memoria.
// No depende del hardware: el reloj solo copia la imagen a la pantalla.

#define ANCHO 410
#define ALTO  502

struct Glifo {
  uint16_t codigo;
  uint32_t inicio;     // posicion en la tabla de bits
  uint8_t  w, h;
  int8_t   x, y;       // desde el cursor y la linea base
  uint8_t  avance;
};

struct Fuente {
  const Glifo *glifos;
  uint16_t cantidad;
  const uint8_t *bits;
  uint8_t mayuscula;   // altura de una cifra
};

enum Alinear : uint8_t { IZQ, CENTRO, DER };

constexpr uint16_t rgb(uint32_t c) {
  return ((c >> 8) & 0xF800) | ((c >> 5) & 0x07E0) | ((c >> 3) & 0x001F);
}

uint16_t mezclar(uint16_t fondo, uint16_t color, uint8_t alfa);

class Lienzo {
public:
  uint16_t *px = nullptr;

  void limpiar(uint16_t color);
  void rect(int x, int y, int w, int h, uint16_t color);
  void caja(int x, int y, int w, int h, int radio, uint16_t color);
  void circulo(float cx, float cy, float r, uint16_t color);
  // Arco con puntas redondas. Grados: 0 arriba, sentido horario
  void arco(float cx, float cy, float r, float grosor, float desde, float barrido, uint16_t color);
  void linea(float x0, float y0, float x1, float y1, float grosor, uint16_t color);
  int  anchoTexto(const Fuente &f, const char *s);
  // "y" es el centro vertical de las mayusculas
  void texto(const Fuente &f, int x, int y, const char *s, uint16_t color, Alinear a = CENTRO);

private:
  inline void punto(int x, int y, uint16_t color, float cobertura);
};
