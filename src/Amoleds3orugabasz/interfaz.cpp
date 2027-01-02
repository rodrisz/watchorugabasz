#include "interfaz.h"
#include "fuentes.h"
#include <math.h>
#include <stdio.h>

// ── Colores ─────────────────────────────────────────────────────────────────
static const uint16_t FONDO = rgb(0x000000), TARJETA = rgb(0x171B22), TARJETA2 = rgb(0x2A313C);
static const uint16_t TEXTO = rgb(0xFFFFFF), GRIS = rgb(0xA3ADBA), APAGADO = rgb(0x7C8794);
static const uint16_t C_ATENCION = rgb(0xFFB020), C_MEDITACION = rgb(0x9A8CFF);
static const uint16_t C_BIEN = rgb(0x2DD4A7), C_MAL = rgb(0xFF5C5C), C_AZUL = rgb(0x4DA3FF);

static const uint16_t COLOR_BANDA[NUM_BANDAS] = {
  rgb(0x5B7CFA), rgb(0x9A8CFF), rgb(0x3FC1E0), rgb(0x2DD4A7),
  rgb(0x9BD64A), rgb(0xFFD23F), rgb(0xFF9F43), rgb(0xFF6B6B)
};
static const char *NOMBRE_BANDA[NUM_BANDAS] = {
  "Delta", "Theta", "Alfa baja", "Alfa alta", "Beta baja", "Beta alta", "Gamma baja", "Gamma med."
};
static const char *TITULO[NUM_PAGINAS] = {
  "Mente", "Ejercicio", "Resultados", "Control", "Guía", "Ondas", "Índices", "Sesión", "Señal",
  "Motores", "Ajustes"
};

// ── Botones: una sola tabla para dibujar y para tocar ───────────────────────
struct Zona { int16_t x, y, w, h; };

static const Zona Z_ANTERIOR = {24, 426, 100, 62}, Z_MENU = {136, 426, 138, 62},
                  Z_SIGUIENTE = {286, 426, 100, 62};
static const Zona Z_SESION = {40, 346, 330, 68};
static const Zona Z_EJERCICIO = {40, 360, 330, 58}, Z_BORRAR = {90, 352, 230, 60};
static const Zona Z_MUESTRAS_MENOS = {28, 98, 92, 64}, Z_MUESTRAS_MAS = {290, 98, 92, 64};
static const Zona Z_UMBRAL_MENOS = {28, 214, 92, 64}, Z_UMBRAL_MAS = {290, 214, 92, 64};
static const Zona Z_BRILLO_MENOS = {28, 330, 92, 64}, Z_BRILLO_MAS = {290, 330, 92, 64};

// Botones que mandan una orden al robot
struct ZonaOrden { Zona z; uint8_t orden; };
static const ZonaOrden Z_CONTROL[] = {
  {{24, 64, 116, 78}, O_ADE_IZQ}, {{147, 64, 116, 78}, O_ADELANTE}, {{270, 64, 116, 78}, O_ADE_DER},
  {{24, 149, 362, 78}, O_PARAR},
  {{24, 234, 116, 78}, O_ATR_IZQ}, {{147, 234, 116, 78}, O_ATRAS}, {{270, 234, 116, 78}, O_ATR_DER},
  {{24, 320, 178, 66}, O_DISTANCIA}, {{208, 320, 178, 66}, O_GRADOS}
};
static const ZonaOrden Z_MOTORES[] = {
  {{24, 166, 176, 74}, O_PROBAR_IZQ}, {{210, 166, 176, 74}, O_PROBAR_DER},
  {{24, 250, 176, 74}, O_INVERTIR_IZQ}, {{210, 250, 176, 74}, O_INVERTIR_DER}
};

static Zona zonaMenu(int i) {
  int16_t x = 16 + (i % 3) * 128, y = 64 + (i / 3) * 105;
  return {x, y, (int16_t)(i == P_AJUSTES ? 250 : 122), 99};
}

static bool dentro(const Zona &z, int x, int y) {
  return x >= z.x && x < z.x + z.w && y >= z.y && y < z.y + z.h;
}

static void boton(Lienzo &l, const Modelo &m, const Zona &z, int radio, uint16_t color) {
  bool pulsado = m.dedoX >= 0 && dentro(z, m.dedoX, m.dedoY);
  l.caja(z.x, z.y, z.w, z.h, radio, pulsado ? mezclar(color, TEXTO, 70) : color);
}

Accion tocar(const Modelo &m, int x, int y) {
  if (m.pantalla == P_MENU) {
    for (int i = 0; i < NUM_PAGINAS; i++)
      if (dentro(zonaMenu(i), x, y)) return (Accion)(A_IR + i);
    return A_NADA;
  }
  if (dentro(Z_ANTERIOR, x, y)) return A_ANTERIOR;
  if (dentro(Z_MENU, x, y)) return A_MENU;
  if (dentro(Z_SIGUIENTE, x, y)) return A_SIGUIENTE;

  if (m.pantalla == P_SESION && dentro(Z_SESION, x, y)) return A_SESION;
  if (m.pantalla == P_EJERCICIO && dentro(Z_EJERCICIO, x, y)) return A_EJERCICIO;
  if (m.pantalla == P_RESULTADOS && dentro(Z_BORRAR, x, y)) return A_BORRAR;
  if (m.pantalla == P_CONTROL)
    for (const ZonaOrden &b : Z_CONTROL) if (dentro(b.z, x, y)) return (Accion)(A_ORDEN + b.orden);
  if (m.pantalla == P_MOTORES)
    for (const ZonaOrden &b : Z_MOTORES) if (dentro(b.z, x, y)) return (Accion)(A_ORDEN + b.orden);
  if (m.pantalla == P_AJUSTES) {
    if (dentro(Z_MUESTRAS_MENOS, x, y)) return A_MUESTRAS_MENOS;
    if (dentro(Z_MUESTRAS_MAS, x, y)) return A_MUESTRAS_MAS;
    if (dentro(Z_UMBRAL_MENOS, x, y)) return A_UMBRAL_MENOS;
    if (dentro(Z_UMBRAL_MAS, x, y)) return A_UMBRAL_MAS;
    if (dentro(Z_BRILLO_MENOS, x, y)) return A_BRILLO_MENOS;
    if (dentro(Z_BRILLO_MAS, x, y)) return A_BRILLO_MAS;
  }
  return A_NADA;
}

// ── Piezas comunes ──────────────────────────────────────────────────────────
static const char *textoEnlace(Enlace e) {
  switch (e) {
    case E_SIN_PUENTE:   return "Sin conexión con el ESP32";
    case E_BUSCANDO:     return "Buscando la diadema...";
    case E_SIN_CONTACTO: return "Sin contacto en la frente";
    case E_SENAL_MALA:   return "Ajusta el sensor";
    case E_CALCULANDO:   return "Calculando...";
    default:             return "Señal buena";
  }
}

static uint16_t colorEnlace(Enlace e) {
  if (e == E_LISTO || e == E_CALCULANDO) return C_BIEN;
  return (e == E_SIN_PUENTE || e == E_BUSCANDO) ? C_MAL : C_ATENCION;
}

static int calidad(const Modelo &m) {  // 0..100 %
  if (m.enlace == E_SIN_PUENTE || m.enlace == E_BUSCANDO || m.mind.malaSenal >= 200) return 0;
  return 100 - m.mind.malaSenal / 2;
}

static void barrasSenal(Lienzo &l, int x, int y, int pct, uint16_t color) {
  for (int i = 0; i < 4; i++) {
    int h = 8 + i * 5;
    l.caja(x + i * 8, y + 12 - h, 6, h, 2, pct > i * 25 ? color : TARJETA2);
  }
}

static void pila(Lienzo &l, int x, int y, int pct, bool cargando) {
  uint16_t c = cargando ? C_BIEN : pct < 0 ? APAGADO : pct <= 15 ? C_MAL : pct <= 30 ? C_ATENCION : TEXTO;
  l.caja(x, y - 10, 38, 20, 6, c);
  l.caja(x + 2, y - 8, 34, 16, 4, FONDO);
  l.caja(x + 40, y - 4, 3, 8, 1, c);
  if (pct > 0) l.caja(x + 4, y - 6, 4 + pct * 26 / 100, 12, 2, c);
}

static void encabezado(Lienzo &l, const Modelo &m, const char *titulo) {
  barrasSenal(l, 52, 36, calidad(m), colorEnlace(m.enlace));
  l.texto(F_MEDIA, ANCHO / 2, 36, titulo, TEXTO);
  pila(l, 314, 36, m.bateria, m.cargando);
}

static void navegacion(Lienzo &l, const Modelo &m) {
  boton(l, m, Z_ANTERIOR, 31, TARJETA);
  boton(l, m, Z_MENU, 31, TARJETA2);
  boton(l, m, Z_SIGUIENTE, 31, TARJETA);
  float y = Z_MENU.y + 31, a = Z_ANTERIOR.x + 50, s = Z_SIGUIENTE.x + 50;
  l.linea(a + 5, y - 11, a - 6, y, 4, TEXTO); l.linea(a - 6, y, a + 5, y + 11, 4, TEXTO);
  l.linea(s - 5, y - 11, s + 6, y, 4, TEXTO); l.linea(s + 6, y, s - 5, y + 11, 4, TEXTO);
  l.texto(F_MEDIA, ANCHO / 2, y, "Menú", TEXTO);
}

static void reloj(char *s, int n, uint32_t seg) {
  snprintf(s, n, "%02u:%02u", (unsigned)(seg / 60), (unsigned)(seg % 60));
}

// Flecha girada "grados" (0 = arriba, sentido horario)
static void flecha(Lienzo &l, float x, float y, float grados, float t, uint16_t c) {
  float s = sinf(grados * 0.01745329f), k = cosf(grados * 0.01745329f), g = t * 0.45f;
  auto px = [&](float a, float b) { return x + a * k - b * s; };
  auto py = [&](float a, float b) { return y + a * s + b * k; };
  l.linea(px(0, t), py(0, t), px(0, -t), py(0, -t), g, c);
  l.linea(px(0, -t), py(0, -t), px(-t * 0.7f, -t * 0.3f), py(-t * 0.7f, -t * 0.3f), g, c);
  l.linea(px(0, -t), py(0, -t), px(t * 0.7f, -t * 0.3f), py(t * 0.7f, -t * 0.3f), g, c);
}

// ── Iconos del menu ─────────────────────────────────────────────────────────
static void icono(Lienzo &l, int p, float x, float y) {
  switch (p) {
    case P_MENTE:
      l.arco(x, y, 15, 6, 0, 260, C_ATENCION);
      l.arco(x, y, 7, 5, 0, 200, C_MEDITACION);
      break;
    case P_ONDAS: {
      const int h[5] = {12, 26, 34, 20, 28};
      for (int i = 0; i < 5; i++) l.caja(x - 17 + i * 7, y - h[i] / 2, 5, h[i], 2, COLOR_BANDA[i + 2]);
      break;
    }
    case P_INDICES:
      l.arco(x, y + 4, 15, 5, -110, 220, C_BIEN);
      l.linea(x, y + 5, x + 7, y - 4, 4, TEXTO);
      break;
    case P_SESION:
      l.arco(x, y, 15, 4, 0, 360, C_AZUL);
      l.linea(x, y, x, y - 8, 3.5f, TEXTO);
      l.linea(x, y, x + 6, y + 3, 3.5f, TEXTO);
      break;
    case P_SENAL:
      for (int i = 0; i < 4; i++) l.caja(x - 16 + i * 9, y + 15 - (9 + i * 7), 6, 9 + i * 7, 2, C_BIEN);
      break;
    case P_EJERCICIO:
      l.texto(F_GRANDE, x - 11, y, "A", C_ATENCION);
      l.texto(F_GRANDE, x + 13, y, "B", C_MEDITACION);
      break;
    case P_RESULTADOS:
      l.linea(x - 15, y + 13, x + 15, y + 13, 3, GRIS);
      l.linea(x - 13, y + 5, x - 4, y - 5, 4, C_BIEN);
      l.linea(x - 4, y - 5, x + 3, y + 1, 4, C_BIEN);
      l.linea(x + 3, y + 1, x + 13, y - 13, 4, C_BIEN);
      break;
    case P_CONTROL:
      flecha(l, x, y - 9, 0, 7, C_ATENCION);
      flecha(l, x, y + 9, 180, 7, C_ATENCION);
      flecha(l, x - 12, y, 270, 7, C_ATENCION);
      flecha(l, x + 12, y, 90, 7, C_ATENCION);
      break;
    case P_GUIA:
      for (int i = -1; i <= 1; i++) {
        l.circulo(x - 13, y + i * 11, 4, i ? C_BIEN : C_MAL);
        l.linea(x - 4, y + i * 11, x + 15, y + i * 11, 3, GRIS);
      }
      break;
    case P_MOTORES:
      l.caja(x - 17, y - 16, 8, 32, 4, GRIS);
      l.caja(x + 9, y - 16, 8, 32, 4, GRIS);
      l.caja(x - 11, y - 12, 22, 24, 4, C_ATENCION);
      break;
    case P_AJUSTES:
      for (int i = -1; i <= 1; i++) {
        l.linea(x - 15, y + i * 10, x + 15, y + i * 10, 3, GRIS);
        l.circulo(x + (i == 0 ? 6 : -6), y + i * 10, 5, TEXTO);
      }
      break;
  }
}

static void menu(Lienzo &l, const Modelo &m) {
  encabezado(l, m, "Menú");
  for (int i = 0; i < NUM_PAGINAS; i++) {
    Zona z = zonaMenu(i);
    boton(l, m, z, 24, TARJETA);
    icono(l, i, z.x + z.w / 2, z.y + 36);
    l.texto(F_CHICA, z.x + z.w / 2, z.y + 76, TITULO[i], TEXTO);
  }
}

// ── Mente ───────────────────────────────────────────────────────────────────
static void anillo(Lienzo &l, int cx, int cy, float v, bool valido, uint16_t color, const char *nombre, uint8_t umbral) {
  const float R = 76, G = 15;
  l.arco(cx, cy, R, G, 0, 360, mezclar(FONDO, color, 48));
  if (valido && v >= 1) l.arco(cx, cy, R, G, 0, v * 3.6f, color);
  // Marca del umbral de coherencia
  float a = umbral * 3.6f * 0.01745329f;
  l.linea(cx + (R - 6) * sinf(a), cy - (R - 6) * cosf(a), cx + (R + 6) * sinf(a), cy - (R + 6) * cosf(a), 3, TEXTO);
  char s[8];
  snprintf(s, sizeof(s), "%d", (int)(v + 0.5f));
  l.texto(F_CIFRA, cx, cy, valido ? s : "--", valido ? TEXTO : APAGADO);
  l.texto(F_MEDIA, cx, cy + 108, nombre, color);
}

static void grafica(Lienzo &l, int x, int y, int w, int h, const Modelo &m) {
  l.caja(x, y, w, h, 18, TARJETA);
  int yU = y + h - 10 - m.umbral * (h - 20) / 100;
  if (m.nHist < 2) {
    l.texto(F_CHICA, x + w / 2, y + h / 2, "Último minuto", APAGADO);
    return;
  }
  for (int i = x + 14; i < x + w - 14; i += 10) l.rect(i, yU, 5, 1, APAGADO);
  float paso = (w - 28) / (float)(HISTORIA - 1);
  float x0 = x + w - 14 - (m.nHist - 1) * paso;
  for (int i = 1; i < m.nHist; i++) {
    float xa = x0 + (i - 1) * paso, xb = xa + paso, e = (h - 20) / 100.0f, b = y + h - 10;
    l.linea(xa, b - m.histAtencion[i - 1] * e, xb, b - m.histAtencion[i] * e, 3, C_ATENCION);
    l.linea(xa, b - m.histMeditacion[i - 1] * e, xb, b - m.histMeditacion[i] * e, 3, C_MEDITACION);
  }
}

static void mente(Lienzo &l, const Modelo &m) {
  bool ok = m.enlace == E_LISTO;
  anillo(l, 106, 154, m.atencion, ok, C_ATENCION, "Atención", m.umbral);
  anillo(l, 304, 154, m.meditacion, ok, C_MEDITACION, "Meditación", m.umbral);

  // Una sola linea de estado: primero los problemas, luego la coherencia
  const char *t = !ok ? textoEnlace(m.enlace) : m.coherencia ? "En coherencia" : "Sube las dos a la marca";
  uint16_t c = !ok ? colorEnlace(m.enlace) : m.coherencia ? C_BIEN : GRIS;
  l.caja(28, 284, 354, 42, 21, ok && m.coherencia ? C_BIEN : TARJETA);
  l.texto(F_CHICA, ANCHO / 2, 305, t, ok && m.coherencia ? FONDO : c);
  grafica(l, 28, 334, 354, 82, m);
}

// ── Ondas ───────────────────────────────────────────────────────────────────
static void ondas(Lienzo &l, const Modelo &m) {
  for (int i = 0; i < NUM_BANDAS; i++) {
    int y = 88 + i * 40;
    l.texto(F_CHICA, 26, y, NOMBRE_BANDA[i], GRIS, IZQ);
    l.caja(174, y - 8, 148, 16, 8, TARJETA);
    char s[8] = "--";
    if (m.hayBandas) {
      float v = m.bandas[i];
      l.caja(174, y - 8, 16 + (int)(v * 132), 16, 8, COLOR_BANDA[i]);
      snprintf(s, sizeof(s), "%d%%", (int)(v * 100 + 0.5f));
    }
    l.texto(F_CHICA, 384, y, s, TEXTO, DER);
  }
  l.texto(F_CHICA, ANCHO / 2, 404, m.hayBandas ? "Parte de la energía total" : textoEnlace(m.enlace), APAGADO);
}

// ── Indices ─────────────────────────────────────────────────────────────────
static void filaIndice(Lienzo &l, int y, const char *nombre, const char *detalle, const char *valor,
                       float pct, uint16_t color) {
  l.caja(20, y, 370, 100, 22, TARJETA);
  l.texto(F_MEDIA, 42, y + 26, nombre, TEXTO, IZQ);
  l.texto(F_CHICA, 42, y + 54, detalle, GRIS, IZQ);
  l.texto(F_GRANDE, 368, y + 38, valor, color, DER);
  l.caja(42, y + 76, 326, 10, 5, TARJETA2);
  if (pct > 0) l.caja(42, y + 76, 10 + (int)(316 * fminf(pct, 1)), 10, 5, color);
}

static void indices(Lienzo &l, const Modelo &m) {
  bool ok = m.hayBandas;
  char a[12] = "--", b[12] = "--", c[12] = "--";
  const char *estado = "Theta y alfa / beta";
  uint16_t colorF = APAGADO;
  if (ok) {
    snprintf(a, sizeof(a), "%.1f", m.fatiga);
    snprintf(b, sizeof(b), "%.1f", m.carga);
    snprintf(c, sizeof(c), "%d", (int)(m.meditCalc + 0.5f));
    estado = m.fatiga < 1 ? "Alerta" : m.fatiga < 2 ? "Normal" : m.fatiga < 3 ? "Cansancio" : "Conviene descansar";
    colorF = m.fatiga < 1 ? C_AZUL : m.fatiga < 2 ? C_BIEN : m.fatiga < 3 ? C_ATENCION : C_MAL;
  }
  filaIndice(l, 66, "Fatiga", estado, a, ok ? m.fatiga / 4 : 0, colorF);
  filaIndice(l, 174, "Carga mental", "Beta / alfa", b, ok ? m.carga / 4 : 0, ok ? C_AZUL : APAGADO);
  filaIndice(l, 282, "Calma calculada", "Según las ondas", c, ok ? m.meditCalc / 100 : 0, ok ? C_MEDITACION : APAGADO);
  l.texto(F_CHICA, ANCHO / 2, 403, "Solo orientativos", APAGADO);
}

// ── Sesion ──────────────────────────────────────────────────────────────────
static void dato(Lienzo &l, int x, int y, const char *valor, const char *nombre, uint16_t color) {
  l.caja(x, y, 180, 74, 18, TARJETA);
  l.texto(F_GRANDE, x + 90, y + 25, valor, color);
  l.texto(F_CHICA, x + 90, y + 55, nombre, GRIS);
}

static void sesion(Lienzo &l, const Modelo &m) {
  const Sesion &s = m.sesion;
  char t[16];
  reloj(t, sizeof(t), s.segundos);
  l.texto(F_RELOJ, ANCHO / 2, 114, t, s.activa ? TEXTO : s.hayResumen ? GRIS : APAGADO);

  snprintf(t, sizeof(t), "%u", (unsigned)s.coherencias);
  dato(l, 20, 178, t, "Coherencias", C_BIEN);
  reloj(t, sizeof(t), s.mejorRacha);
  dato(l, 210, 178, t, "Mejor racha", C_BIEN);
  if (s.muestras) snprintf(t, sizeof(t), "%u", (unsigned)(s.sumaAtencion / s.muestras));
  else snprintf(t, sizeof(t), "--");
  dato(l, 20, 260, t, "Atención media", C_ATENCION);
  if (s.muestras) snprintf(t, sizeof(t), "%u", (unsigned)(s.sumaMeditacion / s.muestras));
  else snprintf(t, sizeof(t), "--");
  dato(l, 210, 260, t, "Medit. media", C_MEDITACION);

  boton(l, m, Z_SESION, 34, s.activa ? C_MAL : C_BIEN);
  l.texto(F_MEDIA, ANCHO / 2, Z_SESION.y + 34, s.activa ? "Terminar" : s.hayResumen ? "Nueva sesión" : "Iniciar", FONDO);
}

// ── Senal y baterias ────────────────────────────────────────────────────────
static void fila(Lienzo &l, int y, const char *nombre, const char *valor, uint16_t color) {
  l.caja(20, y, 370, 50, 16, TARJETA);
  l.texto(F_CHICA, 42, y + 25, nombre, GRIS, IZQ);
  l.texto(F_CHICA, 368, y + 25, valor, color, DER);
}

static void senal(Lienzo &l, const Modelo &m) {
  int q = calidad(m);
  uint16_t c = colorEnlace(m.enlace);
  l.arco(ANCHO / 2, 140, 58, 13, 0, 360, TARJETA2);
  if (q) l.arco(ANCHO / 2, 140, 58, 13, 0, q * 3.6f, c);
  char s[24];
  snprintf(s, sizeof(s), "%d%%", q);
  l.texto(F_GRANDE, ANCHO / 2, 140, s, TEXTO);
  l.texto(F_MEDIA, ANCHO / 2, 226, textoEnlace(m.enlace), c);

  bool puente = m.enlace != E_SIN_PUENTE, diadema = puente && m.enlace != E_BUSCANDO;
  fila(l, 250, "Diadema", diadema ? "Conectada" : "Desconectada", diadema ? C_BIEN : C_MAL);

  uint8_t b = m.mind.bateria;
  if (!diadema) snprintf(s, sizeof(s), "--");
  else if (b == BATERIA_SIN_DATO) snprintf(s, sizeof(s), "No informa");
  else snprintf(s, sizeof(s), "%u%%", b);
  fila(l, 306, "Batería diadema", s, b == BATERIA_SIN_DATO || !diadema ? APAGADO : b <= 20 ? C_MAL : TEXTO);

  if (m.bateria < 0) snprintf(s, sizeof(s), "Sin batería");
  else snprintf(s, sizeof(s), m.cargando ? "%d%% cargando" : "%d%%", m.bateria);
  fila(l, 362, "Batería reloj", s, m.bateria < 0 ? APAGADO : m.cargando ? C_BIEN : m.bateria <= 15 ? C_MAL : TEXTO);
}

// ── Robot ───────────────────────────────────────────────────────────────────
const char *nombreOrden(uint8_t orden) {
  static const char *N[8] = {
    "Atrás", "Adelante izq.", "Cambiar giro", "Adelante der.",
    "Atrás izq.", "Cambiar distancia", "Atrás der.", "Adelante"
  };
  return orden < 8 ? N[orden] : "";
}

static void estadoRobot(Lienzo &l, const Modelo &m, int y) {
  const char *t = "Robot quieto";
  uint16_t c = C_BIEN;
  if (m.aviso) { t = m.aviso; c = C_ATENCION; }
  else if (!m.robotEnLinea) { t = "Robot sin conexión"; c = C_MAL; }
  else switch (m.robot.estado) {
    case R_MOVIENDO:       t = "Robot en movimiento"; c = C_AZUL; break;
    case R_SIN_PULSOS_IZQ: t = "Falla: oruga izquierda"; c = C_MAL; break;
    case R_SIN_PULSOS_DER: t = "Falla: oruga derecha"; c = C_MAL; break;
    case R_TARDO:          t = "Falla: no llegó a tiempo"; c = C_MAL; break;
  }
  l.texto(F_CHICA, ANCHO / 2, y, t, c);
}

static void control(Lienzo &l, const Modelo &m) {
  // Mientras se mueve solo funciona Parar
  bool libre = m.robotEnLinea && m.robot.estado != R_MOVIENDO && !m.ej.activo();
  for (const ZonaOrden &b : Z_CONTROL) {
    bool parar = b.orden == O_PARAR;
    boton(l, m, b.z, 24, parar ? C_MAL : libre ? TARJETA2 : TARJETA);
    float x = b.z.x + b.z.w / 2.0f, y = b.z.y + b.z.h / 2.0f;
    uint16_t c = libre ? TEXTO : APAGADO;
    char s[16];
    switch (b.orden) {
      case O_PARAR:    l.texto(F_GRANDE, x, y, "PARAR", FONDO); break;
      case O_ADELANTE: flecha(l, x, y, 0, 20, c); break;
      case O_ADE_DER:  flecha(l, x, y, 45, 20, c); break;
      case O_ATR_DER:  flecha(l, x, y, 135, 20, c); break;
      case O_ATRAS:    flecha(l, x, y, 180, 20, c); break;
      case O_ATR_IZQ:  flecha(l, x, y, 225, 20, c); break;
      case O_ADE_IZQ:  flecha(l, x, y, 315, 20, c); break;
      default:
        if (!m.robotEnLinea) snprintf(s, sizeof(s), "--");
        else if (b.orden == O_DISTANCIA) snprintf(s, sizeof(s), "%u cm", m.robot.avanceCm);
        else snprintf(s, sizeof(s), "%u°", m.robot.giroGrados);
        l.texto(F_CHICA, x, y - 16, b.orden == O_DISTANCIA ? "Distancia" : "Giro", GRIS);
        l.texto(F_MEDIA, x, y + 12, s, c);
    }
  }
  estadoRobot(l, m, 405);
}

// Para comprobar el sentido de cada oruga y su encoder
static void motores(Lienzo &l, const Modelo &m) {
  l.texto(F_MEDIA, ANCHO / 2, 84, "Levanta el robot", C_ATENCION);
  l.texto(F_CHICA, ANCHO / 2, 112, "Debe girar hacia el frente", GRIS);
  l.texto(F_CHICA, 112, 146, "Izquierda", TEXTO);
  l.texto(F_CHICA, 298, 146, "Derecha", TEXTO);
  bool libre = m.robotEnLinea && m.robot.estado != R_MOVIENDO && !m.ej.activo();
  for (const ZonaOrden &b : Z_MOTORES) {
    boton(l, m, b.z, 24, libre ? TARJETA2 : TARJETA);
    bool probar = b.orden == O_PROBAR_IZQ || b.orden == O_PROBAR_DER;
    l.texto(F_MEDIA, b.z.x + b.z.w / 2, b.z.y + 37, probar ? "Probar" : "Invertir", libre ? TEXTO : APAGADO);
  }
  char s[24];
  for (int i = 0; i < 2; i++) {
    if (m.robotEnLinea) snprintf(s, sizeof(s), "%u pulsos", i ? m.robot.pulsosDer : m.robot.pulsosIzq);
    else snprintf(s, sizeof(s), "--");
    l.texto(F_CHICA, i ? 298 : 112, 344, s, GRIS);
    bool inv = m.robot.invertidos & (1 << i);
    l.texto(F_CHICA, i ? 298 : 112, 370, m.robotEnLinea && inv ? "Invertida" : "Normal", inv ? C_AZUL : APAGADO);
  }
  estadoRobot(l, m, 402);
}

// ── Ejercicio (Maszter) ─────────────────────────────────────────────────────
static const char *siNo(Respuesta r) { return r == RESP_SI ? "SÍ" : r == RESP_NO ? "NO" : "-"; }
static uint16_t colorSiNo(Respuesta r) { return r == RESP_SI ? C_BIEN : r == RESP_NO ? C_MAL : APAGADO; }

static void ejercicio(Lienzo &l, const Modelo &m) {
  static const char *PREGUNTA[4] = {"¿Repetir la última?", "Primera instrucción", "Segunda instrucción", "Tercera instrucción"};
  static const uint16_t COLOR[4] = {C_BIEN, C_AZUL, C_ATENCION, C_MEDITACION};
  const Ejercicio &e = m.ej;
  bool ok = m.enlace == E_LISTO, fin = e.fase == EJ_FIN;
  char s[40];

  uint16_t c = e.activo() ? COLOR[e.pregunta] : GRIS;
  l.caja(44, 60, 322, 40, 20, e.activo() ? mezclar(FONDO, c, 70) : TARJETA);
  l.texto(F_CHICA, ANCHO / 2, 80, e.activo() ? PREGUNTA[e.pregunta] : fin ? "Orden para el robot" : "Mueve el robot con tu mente", e.activo() ? c : GRIS);

  const char *t = "";
  switch (e.fase) {
    case EJ_PARADO:    t = "Listo"; break;
    case EJ_INICIO:    t = "Atento..."; break;
    case EJ_PREPARA_A: t = "Prepárate A"; break;
    case EJ_MIDE_A:    t = "Estado mental A"; break;
    case EJ_PREPARA_B: t = "Prepárate B"; break;
    case EJ_MIDE_B:    t = "Estado mental B"; break;
    case EJ_RESULTADO: t = "Resultado"; break;
    case EJ_ENTRE:     t = e.respuestas[e.pregunta] == RESP_SI ? "Respuesta: SÍ" : "Respuesta: NO"; break;
    case EJ_FIN:       t = nombreOrden(e.ultimaOrden); break;
  }
  l.texto(F_GRANDE, ANCHO / 2, 130, t, e.fase == EJ_ENTRE ? colorSiNo(e.respuestas[e.pregunta]) : fin ? C_BIEN : TEXTO);

  // Avance de la medida o de la espera
  const Estadistica &x = e.fase == EJ_MIDE_A ? e.a : e.b;
  float pct = e.midiendo() ? (float)x.n / e.muestras : e.activo() && e.esperaMs ? 1 - (float)e.restanteMs / e.esperaMs : 0;
  l.caja(44, 160, 322, 12, 6, TARJETA2);
  if (pct > 0) l.caja(44, 160, 12 + (int)(310 * fminf(pct, 1)), 12, 6, c);
  if (e.midiendo() && !ok) {
    l.texto(F_CHICA, ANCHO / 2, 194, textoEnlace(m.enlace), colorEnlace(m.enlace));
  } else if (e.activo()) {
    if (e.midiendo()) snprintf(s, sizeof(s), "Muestra %u de %u", (unsigned)x.n, e.muestras);
    else if (e.restanteMs) snprintf(s, sizeof(s), "Faltan %u s", (unsigned)((e.restanteMs + 999) / 1000));
    else snprintf(s, sizeof(s), "Espera al robot");
    l.texto(F_CHICA, 44, 194, s, TEXTO, IZQ);
    if (ok) snprintf(s, sizeof(s), "Calma %u", m.mind.meditacion);
    else snprintf(s, sizeof(s), "Calma --");
    l.texto(F_CHICA, 366, 194, s, C_MEDITACION, DER);
  } else if (!fin && !ok) {
    l.texto(F_CHICA, ANCHO / 2, 194, textoEnlace(m.enlace), colorEnlace(m.enlace));
  } else {
    estadoRobot(l, m, 194);
  }

  // Promedios de la pregunta
  for (int i = 0; i < 2; i++) {
    const Estadistica &p = i ? e.b : e.a;
    bool ahora = e.fase == (i ? EJ_MIDE_B : EJ_MIDE_A);
    int px = i ? 210 : 24;
    l.caja(px, 214, 176, 62, 18, ahora ? TARJETA2 : TARJETA);
    l.texto(F_CHICA, px + 20, 245, i ? "B" : "A", GRIS, IZQ);
    if (p.n) snprintf(s, sizeof(s), "%.1f", p.media);
    else snprintf(s, sizeof(s), "--");
    l.texto(F_GRANDE, px + 156, 245, s, p.n ? TEXTO : APAGADO, DER);
  }

  // Respuestas: repetir, 1, 2 y 3
  static const char *ETIQUETA[4] = {"Repetir", "1", "2", "3"};
  for (int i = 0; i < 4; i++) {
    int w = i ? 82 : 98, px = i ? 126 + (i - 1) * 89 : 24;
    bool actual = e.activo() && i == e.pregunta;
    l.caja(px, 284, w, 66, 18, actual ? TARJETA2 : TARJETA);
    l.texto(F_CHICA, px + w / 2, 302, ETIQUETA[i], actual ? TEXTO : GRIS);
    l.texto(F_MEDIA, px + w / 2, 330, siNo(e.respuestas[i]), colorSiNo(e.respuestas[i]));
  }

  boton(l, m, Z_EJERCICIO, 29, e.activo() ? C_MAL : C_BIEN);
  l.texto(F_MEDIA, ANCHO / 2, Z_EJERCICIO.y + 29, e.activo() ? "Detener" : fin ? "Otra ronda" : "Iniciar", FONDO);
}

// Estadisticas del Maszter que mostraba la Nextion
static void resultados(Lienzo &l, const Modelo &m) {
  const Ejercicio &e = m.ej;
  struct { const char *nombre; float v; bool hay; uint16_t color; } d[8] = {
    {"Promedio A", e.a.media, e.a.n > 0, TEXTO},
    {"Promedio B", e.b.media, e.b.n > 0, TEXTO},
    {"Desviación A", e.a.desviacion(), e.a.n > 0, C_AZUL},
    {"Desviación B", e.b.desviacion(), e.b.n > 0, C_AZUL},
    {"Diferencia", e.restas.n ? e.sumaAbs / e.restas.n : 0, e.restas.n > 0, C_ATENCION},
    {"Consistencia", e.restas.desviacion(), e.restas.n > 0, C_ATENCION},
    {"Media de los SÍ", e.positivas.media, e.positivas.n > 0, C_BIEN},
    {"Media de los NO", e.negativas.media, e.negativas.n > 0, C_MAL},
  };
  for (int i = 0; i < 8; i++) {
    int x = 20 + (i % 2) * 190, y = 62 + (i / 2) * 71;
    char s[16] = "--";
    if (d[i].hay) snprintf(s, sizeof(s), "%.1f", d[i].v);
    l.caja(x, y, 180, 66, 18, TARJETA);
    l.texto(F_MEDIA, x + 90, y + 22, s, d[i].hay ? d[i].color : APAGADO);
    l.texto(F_CHICA, x + 90, y + 48, d[i].nombre, GRIS);
  }
  boton(l, m, Z_BORRAR, 30, TARJETA2);
  l.texto(F_MEDIA, ANCHO / 2, Z_BORRAR.y + 30, "Borrar", e.activo() ? APAGADO : TEXTO);
}

// Que responder para conseguir cada orden
static void guia(Lienzo &l, const Modelo &) {
  static const uint8_t FILAS[8] = {
    O_ADELANTE, O_ADE_IZQ, O_ADE_DER, O_ATRAS, O_ATR_IZQ, O_ATR_DER, O_DISTANCIA, O_GRADOS
  };
  l.texto(F_CHICA, 26, 76, "Orden", GRIS, IZQ);
  for (int k = 0; k < 3; k++) {
    char s[2] = {(char)('1' + k), 0};
    l.texto(F_CHICA, 262 + k * 52, 76, s, GRIS);
  }
  for (int i = 0; i < 8; i++) {
    int y = 108 + i * 35;
    if (i % 2 == 0) l.caja(16, y - 17, 378, 34, 10, TARJETA);
    l.texto(F_CHICA, 26, y, nombreOrden(FILAS[i]), TEXTO, IZQ);
    for (int k = 0; k < 3; k++) {
      Respuesta r = FILAS[i] & (1 << k) ? RESP_SI : RESP_NO;
      l.texto(F_CHICA, 262 + k * 52, y, siNo(r), colorSiNo(r));
    }
  }
  l.texto(F_CHICA, ANCHO / 2, 400, "SÍ = más calma en A que en B", GRIS);
}

// ── Ajustes ─────────────────────────────────────────────────────────────────
static void selector(Lienzo &l, const Modelo &m, const Zona &menos, const Zona &mas, const char *nombre, const char *valor) {
  l.texto(F_CHICA, ANCHO / 2, menos.y - 18, nombre, GRIS);
  boton(l, m, menos, 24, TARJETA2);
  boton(l, m, mas, 24, TARJETA2);
  float y = menos.y + menos.h / 2, a = menos.x + menos.w / 2, b = mas.x + mas.w / 2;
  l.linea(a - 12, y, a + 12, y, 5, TEXTO);
  l.linea(b - 12, y, b + 12, y, 5, TEXTO);
  l.linea(b, y - 12, b, y + 12, 5, TEXTO);
  l.texto(F_CIFRA, ANCHO / 2, y, valor, TEXTO);
}

static void ajustes(Lienzo &l, const Modelo &m) {
  char s[8];
  snprintf(s, sizeof(s), "%u", m.ej.muestras);
  selector(l, m, Z_MUESTRAS_MENOS, Z_MUESTRAS_MAS, "Muestras del ejercicio", s);
  snprintf(s, sizeof(s), "%u", m.umbral);
  selector(l, m, Z_UMBRAL_MENOS, Z_UMBRAL_MAS, "Umbral de coherencia", s);
  snprintf(s, sizeof(s), "%u", m.brillo);
  selector(l, m, Z_BRILLO_MENOS, Z_BRILLO_MAS, "Brillo de la pantalla", s);
}

void dibujar(Lienzo &l, const Modelo &m) {
  l.limpiar(FONDO);
  if (m.pantalla == P_MENU) { menu(l, m); return; }
  encabezado(l, m, TITULO[m.pantalla]);
  switch (m.pantalla) {
    case P_MENTE:   mente(l, m); break;
    case P_ONDAS:   ondas(l, m); break;
    case P_INDICES: indices(l, m); break;
    case P_SESION:  sesion(l, m); break;
    case P_SENAL:   senal(l, m); break;
    case P_EJERCICIO:  ejercicio(l, m); break;
    case P_RESULTADOS: resultados(l, m); break;
    case P_CONTROL:    control(l, m); break;
    case P_GUIA:       guia(l, m); break;
    case P_MOTORES:    motores(l, m); break;
    default:        ajustes(l, m); break;
  }
  navegacion(l, m);
}
