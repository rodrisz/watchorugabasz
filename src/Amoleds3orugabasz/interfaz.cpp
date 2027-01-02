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
  "Mente", "Ondas", "Índices", "Sesión", "Señal", "Robot", "Ajustes"
};

// ── Botones: una sola tabla para dibujar y para tocar ───────────────────────
struct Zona { int16_t x, y, w, h; };

static const Zona Z_ANTERIOR = {24, 426, 100, 62}, Z_MENU = {136, 426, 138, 62},
                  Z_SIGUIENTE = {286, 426, 100, 62};
static const Zona Z_SESION = {40, 346, 330, 68};
static const Zona Z_ON = {28, 84, 354, 120}, Z_OFF = {28, 218, 354, 120};
static const Zona Z_UMBRAL_MENOS = {28, 122, 92, 74}, Z_UMBRAL_MAS = {290, 122, 92, 74};
static const Zona Z_BRILLO_MENOS = {28, 264, 92, 74}, Z_BRILLO_MAS = {290, 264, 92, 74};

static Zona zonaMenu(int i) {
  if (i == P_AJUSTES) return {20, 412, 370, 70};
  return {(int16_t)(20 + (i % 2) * 190), (int16_t)(64 + (i / 2) * 116), 180, 106};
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
  if (m.pantalla == P_ROBOT) {
    if (dentro(Z_ON, x, y)) return A_ROBOT_ON;
    if (dentro(Z_OFF, x, y)) return A_ROBOT_OFF;
  }
  if (m.pantalla == P_AJUSTES) {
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
    case P_ROBOT:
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
    if (i == P_AJUSTES) {
      icono(l, i, z.x + 110, z.y + z.h / 2);
      l.texto(F_MEDIA, z.x + 144, z.y + z.h / 2, TITULO[i], TEXTO, IZQ);
    } else {
      icono(l, i, z.x + z.w / 2, z.y + 36);
      l.texto(F_MEDIA, z.x + z.w / 2, z.y + 80, TITULO[i], TEXTO);
    }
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
static void robot(Lienzo &l, const Modelo &m) {
  boton(l, m, Z_ON, 30, m.robotOn ? C_BIEN : TARJETA2);
  l.texto(F_GRANDE, ANCHO / 2, Z_ON.y + 60, "Encender", m.robotOn ? FONDO : TEXTO);
  boton(l, m, Z_OFF, 30, TARJETA2);
  l.texto(F_GRANDE, ANCHO / 2, Z_OFF.y + 60, "Apagar", TEXTO);
  l.texto(F_CHICA, ANCHO / 2, 378, m.robotTexto, m.robotResponde ? C_BIEN : GRIS);
}

// ── Ajustes ─────────────────────────────────────────────────────────────────
static void selector(Lienzo &l, const Modelo &m, const Zona &menos, const Zona &mas, const char *nombre, const char *valor) {
  l.texto(F_CHICA, ANCHO / 2, menos.y - 24, nombre, GRIS);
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
  snprintf(s, sizeof(s), "%u", m.umbral);
  selector(l, m, Z_UMBRAL_MENOS, Z_UMBRAL_MAS, "Umbral de coherencia", s);
  snprintf(s, sizeof(s), "%u", m.brillo);
  selector(l, m, Z_BRILLO_MENOS, Z_BRILLO_MAS, "Brillo de la pantalla", s);
  l.texto(F_CHICA, ANCHO / 2, 378, "Se guarda al cambiar", APAGADO);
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
    case P_ROBOT:   robot(l, m); break;
    default:        ajustes(l, m); break;
  }
  navegacion(l, m);
}
