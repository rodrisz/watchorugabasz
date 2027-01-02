#include "lienzo.h"
#include <math.h>

static inline int mini(int a, int b) { return a < b ? a : b; }
static inline int maxi(int a, int b) { return a > b ? a : b; }

uint16_t mezclar(uint16_t f, uint16_t c, uint8_t alfa) {
  uint32_t a = (alfa + 4) >> 3;  // 0..32
  uint32_t vf = (f | ((uint32_t)f << 16)) & 0x07E0F81F;
  uint32_t vc = (c | ((uint32_t)c << 16)) & 0x07E0F81F;
  uint32_t r = ((vf * (32 - a) + vc * a) >> 5) & 0x07E0F81F;
  return (uint16_t)(r | (r >> 16));
}

inline void Lienzo::punto(int x, int y, uint16_t color, float cob) {
  if (cob <= 0) return;
  uint16_t *p = &px[y * ANCHO + x];
  *p = cob >= 1 ? color : mezclar(*p, color, (uint8_t)(cob * 255));
}

void Lienzo::limpiar(uint16_t color) {
  for (int i = 0; i < ANCHO * ALTO; i++) px[i] = color;
}

void Lienzo::rect(int x, int y, int w, int h, uint16_t color) {
  int x1 = mini(x + w, ANCHO), y1 = mini(y + h, ALTO);
  x = maxi(x, 0);
  for (int j = maxi(y, 0); j < y1; j++)
    for (int i = x; i < x1; i++) px[j * ANCHO + i] = color;
}

void Lienzo::caja(int x, int y, int w, int h, int radio, uint16_t color) {
  if (w <= 0 || h <= 0) return;
  radio = mini(radio, mini(w, h) / 2);
  rect(x, y + radio, w, h - 2 * radio, color);
  for (int j = 0; j < radio; j++) {
    float dy = radio - j - 0.5f;
    rect(x + radio, y + j, w - 2 * radio, 1, color);
    rect(x + radio, y + h - 1 - j, w - 2 * radio, 1, color);
    for (int i = 0; i < radio; i++) {
      float dx = radio - i - 0.5f;
      float c = radio - sqrtf(dx * dx + dy * dy) + 0.5f;
      if (c <= 0) continue;
      int xi = x + i, xd = x + w - 1 - i, ya = y + j, yb = y + h - 1 - j;
      if (xi < 0 || xd >= ANCHO || ya < 0 || yb >= ALTO) continue;
      punto(xi, ya, color, c); punto(xd, ya, color, c);
      punto(xi, yb, color, c); punto(xd, yb, color, c);
    }
  }
}

void Lienzo::circulo(float cx, float cy, float r, uint16_t color) {
  for (int y = maxi(0, cy - r - 1); y <= mini(ALTO - 1, cy + r + 1); y++)
    for (int x = maxi(0, cx - r - 1); x <= mini(ANCHO - 1, cx + r + 1); x++) {
      float dx = x - cx, dy = y - cy;
      punto(x, y, color, r - sqrtf(dx * dx + dy * dy) + 0.5f);
    }
}

void Lienzo::arco(float cx, float cy, float r, float grosor, float desde, float barrido, uint16_t color) {
  if (barrido <= 0) return;
  const float G = 0.01745329f;
  bool completo = barrido >= 360;
  float medio = (desde + barrido / 2) * G, mitad = barrido / 2 * G;
  // Se gira todo para que el centro del arco quede arriba y sea simetrico
  float sm = sinf(medio), cm = cosf(medio);
  float ex = r * sinf(mitad), ey = -r * cosf(mitad), g = grosor / 2;
  float cosMitad = cosf(mitad);
  float fuera = r + g + 1, dentro = r - g - 1;

  for (int y = maxi(0, cy - fuera); y <= mini(ALTO - 1, cy + fuera); y++)
    for (int x = maxi(0, cx - fuera); x <= mini(ANCHO - 1, cx + fuera); x++) {
      float dx = x - cx, dy = y - cy, d2 = dx * dx + dy * dy;
      if (d2 > fuera * fuera || (dentro > 0 && d2 < dentro * dentro)) continue;
      float d = sqrtf(d2), dist = fabsf(d - r);
      if (!completo) {
        float gx = fabsf(dx * cm + dy * sm), gy = -dx * sm + dy * cm;
        if (-gy < cosMitad * d) {  // fuera del arco: cuenta la punta redonda
          float px_ = gx - ex, py_ = gy - ey;
          dist = sqrtf(px_ * px_ + py_ * py_);
        }
      }
      punto(x, y, color, g - dist + 0.5f);
    }
}

void Lienzo::linea(float x0, float y0, float x1, float y1, float grosor, uint16_t color) {
  float g = grosor / 2, vx = x1 - x0, vy = y1 - y0, l2 = vx * vx + vy * vy;
  int xa = maxi(0, fminf(x0, x1) - g - 1), xb = mini(ANCHO - 1, fmaxf(x0, x1) + g + 1);
  int ya = maxi(0, fminf(y0, y1) - g - 1), yb = mini(ALTO - 1, fmaxf(y0, y1) + g + 1);
  for (int y = ya; y <= yb; y++)
    for (int x = xa; x <= xb; x++) {
      float t = l2 > 0 ? ((x - x0) * vx + (y - y0) * vy) / l2 : 0;
      t = fmaxf(0, fminf(1, t));
      float dx = x - x0 - t * vx, dy = y - y0 - t * vy;
      punto(x, y, color, g - sqrtf(dx * dx + dy * dy) + 0.5f);
    }
}

// Lee un caracter UTF-8 (hasta 2 bytes, suficiente para el espanol)
static uint16_t siguiente(const char *&s) {
  uint8_t c = *s++;
  if (c < 0x80 || !*s) return c;
  return ((c & 0x1F) << 6) | ((uint8_t)*s++ & 0x3F);
}

static const Glifo *buscar(const Fuente &f, uint16_t codigo) {
  int a = 0, b = f.cantidad - 1;
  while (a <= b) {
    int m = (a + b) / 2;
    if (f.glifos[m].codigo == codigo) return &f.glifos[m];
    if (f.glifos[m].codigo < codigo) a = m + 1; else b = m - 1;
  }
  return nullptr;
}

int Lienzo::anchoTexto(const Fuente &f, const char *s) {
  int w = 0;
  while (*s) {
    const Glifo *g = buscar(f, siguiente(s));
    if (g) w += g->avance;
  }
  return w;
}

void Lienzo::texto(const Fuente &f, int x, int y, const char *s, uint16_t color, Alinear a) {
  if (a == CENTRO) x -= anchoTexto(f, s) / 2;
  else if (a == DER) x -= anchoTexto(f, s);
  y += f.mayuscula / 2;
  while (*s) {
    const Glifo *g = buscar(f, siguiente(s));
    if (!g) continue;
    const uint8_t *b = f.bits + g->inicio;
    for (int i = 0, n = g->w * g->h; i < n; i++) {
      uint8_t v = (i & 1) ? (b[i >> 1] & 15) : (b[i >> 1] >> 4);
      if (!v) continue;
      int X = x + g->x + i % g->w, Y = y + g->y + i / g->w;
      if (X < 0 || Y < 0 || X >= ANCHO || Y >= ALTO) continue;
      uint16_t *p = &px[Y * ANCHO + X];
      *p = mezclar(*p, color, v * 17);
    }
    x += g->avance;
  }
}
