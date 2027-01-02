#include <Arduino.h>
#include <Wire.h>
#include <WiFi.h>
#include <esp_now.h>
#include <esp_wifi.h>
#include <Preferences.h>
#include <Arduino_GFX_Library.h>
#include "interfaz.h"

/*
 * Amoleds3orugabasz — Waveshare ESP32-S3-Touch-AMOLED-2.06
 * MAC de este reloj: 3C:DC:75:6F:C8:B8
 *
 *   MindWave -> Mindneurogabasz (ESP32-WROOM-32) --ESP-NOW--> ESTE RELOJ
 *   ESTE RELOJ <--ESP-NOW--> orugabasz (XIAO ESP32-C3)
 *
 * Reemplaza a 01_Maszter y a la Nextion: muestra los datos de la diadema, lleva
 * el ejercicio de las preguntas SI/NO (ejercicio.h) y manda las ordenes al
 * robot, que hace lo que hacia el crawler. El dibujo esta en interfaz.cpp.
 *
 * Navegacion: boton Menu, flechas o deslizar el dedo a los lados.
 */

uint8_t macRobot[6]  = { 0xA0, 0x76, 0x4E, 0x44, 0xE8, 0x80 };  // XIAO ESP32-C3
uint8_t macPuente[6] = { 0x94, 0xB5, 0x55, 0x2B, 0xFE, 0xD4 };  // Mindneurogabasz

// ── Pines (ejemplos oficiales de Waveshare) ──
#define LCD_SDIO0   4
#define LCD_SDIO1   5
#define LCD_SDIO2   6
#define LCD_SDIO3   7
#define LCD_SCLK    11
#define LCD_CS      12
#define LCD_RESET   8
#define IIC_SDA     15
#define IIC_SCL     14
#define TP_RESET    9
#define TP_ADDR     0x38  // tactil FT3168
#define PMU_ADDR    0x34  // energia AXP2101

#define CANAL           1
#define SIN_PUENTE_MS   3000
#define ATENUAR_MS      60000  // sin tocar: baja el brillo (cuida bateria y AMOLED)
#define BRILLO_TENUE    20     // %
#define CUADRO_MS       60
#define UMBRAL_MIN      40
#define UMBRAL_MAX      95
#define ROBOT_AUSENTE_MS 2000
#define REINTENTO_MS    80
#define MAX_INTENTOS    8

Arduino_DataBus *bus = new Arduino_ESP32QSPI(
    LCD_CS, LCD_SCLK, LCD_SDIO0, LCD_SDIO1, LCD_SDIO2, LCD_SDIO3);
Arduino_CO5300 *gfx = new Arduino_CO5300(
    bus, LCD_RESET, 0 /* rotacion */, false /* ips */, ANCHO, ALTO,
    22 /* desfase de columna */, 0, 0, 0);

Lienzo lienzo;
Modelo m;
Preferences memoria;
bool redibujar = true;

// Lo que dejan los avisos de ESP-NOW para que lo lea loop()
portMUX_TYPE candado = portMUX_INITIALIZER_UNLOCKED;
MsgMind mindNuevo;
MsgEstado estadoNuevo;
bool hayMind = false, hayEstado = false;

// ── ESP-NOW ─────────────────────────────────────────────────────────────────

void alRecibir(const uint8_t *mac, const uint8_t *datos, int len) {
  portENTER_CRITICAL(&candado);
  if (len == sizeof(MsgMind) && memcmp(mac, macPuente, 6) == 0 &&
      datos[0] == MARCA_MIND && datos[1] == VERSION_MIND) {
    memcpy(&mindNuevo, datos, sizeof(MsgMind));
    hayMind = true;
  } else if (len == sizeof(MsgEstado) && memcmp(mac, macRobot, 6) == 0 &&
             datos[0] == MARCA_ESTADO && datos[1] == VERSION_ORUGA) {
    memcpy(&estadoNuevo, datos, sizeof(MsgEstado));
    hayEstado = true;
  }
  portEXIT_CRITICAL(&candado);
}

// ── Robot ───────────────────────────────────────────────────────────────────

// Cola de ordenes: la primera se repite hasta que el robot confirma su numero
#define MAX_COLA 8
MsgOrden cola[MAX_COLA];
uint8_t enCola = 0, intentos = 0;
uint32_t ultimoIntento = 0, seqRobot = 0;

bool robotMoviendo() { return m.robotEnLinea && m.robot.estado == R_MOVIENDO; }

void enviarRobot(uint8_t orden, uint8_t luz) {
  if (orden == O_PARAR) enCola = intentos = 0;  // pasa por delante de todo
  if (enCola == MAX_COLA) return;
  cola[enCola++] = { MARCA_ORDEN, VERSION_ORUGA, ++seqRobot, orden, luz };
}

void quitarDeCola() {
  enCola--;
  memmove(cola, cola + 1, enCola * sizeof(MsgOrden));
  intentos = 0;
}

void ordenManual(uint8_t orden) {
  m.aviso = nullptr;
  redibujar = true;
  if (orden == O_PARAR) { enviarRobot(O_PARAR, SIN_LUZ); return; }
  if (m.ej.activo()) m.aviso = "Detén antes el ejercicio";
  else if (robotMoviendo()) m.aviso = "Espera a que termine";
  else enviarRobot(orden, SIN_LUZ);
}

void atenderRobot() {
  static uint32_t ultimoEstado = 0;
  MsgEstado e;
  bool hay;
  portENTER_CRITICAL(&candado);
  hay = hayEstado;
  hayEstado = false;
  e = estadoNuevo;
  portEXIT_CRITICAL(&candado);
  if (hay) {
    ultimoEstado = millis();
    if (memcmp(&e, &m.robot, sizeof(e)) != 0 || !m.robotEnLinea) redibujar = true;
    m.robot = e;
    m.robotEnLinea = true;
    if (enCola && e.eco == cola[0].seq) quitarDeCola();
  } else if (m.robotEnLinea && millis() - ultimoEstado > ROBOT_AUSENTE_MS) {
    m.robotEnLinea = false;
    redibujar = true;
  }

  if (!enCola || (intentos && millis() - ultimoIntento < REINTENTO_MS)) return;
  if (intentos == MAX_INTENTOS) {
    if (cola[0].orden != O_NADA) m.aviso = "El robot no responde";
    redibujar = true;
    quitarDeCola();
    return;
  }
  intentos++;
  ultimoIntento = millis();
  esp_now_send(macRobot, (uint8_t *)&cola[0], sizeof(MsgOrden));
}

// ── Datos de la diadema ─────────────────────────────────────────────────────

Enlace calcularEnlace(uint32_t ultimoMensaje) {
  if (!ultimoMensaje || millis() - ultimoMensaje > SIN_PUENTE_MS) return E_SIN_PUENTE;
  if (m.mind.bt != BT_CONECTADO) return E_BUSCANDO;
  if (m.mind.malaSenal >= 200) return E_SIN_CONTACTO;
  if (m.mind.malaSenal > 50) return E_SENAL_MALA;
  // El MindWave manda 0 mientras no puede calcular el valor
  if (!m.mind.atencion || !m.mind.meditacion) return E_CALCULANDO;
  return E_LISTO;
}

void agregarHistoria() {
  if (m.nHist == HISTORIA) {
    memmove(m.histAtencion, m.histAtencion + 1, HISTORIA - 1);
    memmove(m.histMeditacion, m.histMeditacion + 1, HISTORIA - 1);
    m.nHist--;
  }
  m.histAtencion[m.nHist] = m.mind.atencion;
  m.histMeditacion[m.nHist] = m.mind.meditacion;
  m.nHist++;
}

// Una vez por cada lectura nueva de la diadema (~1 por segundo)
void nuevaMuestra() {
  float total = 0;
  for (int i = 0; i < NUM_BANDAS; i++) total += m.mind.bandas[i];
  if (total > 0 && m.mind.malaSenal <= 50) {
    // Las ondas crudas saltan mucho de un segundo a otro: se suavizan
    float k = m.hayBandas ? 0.2f : 1.0f;
    for (int i = 0; i < NUM_BANDAS; i++) m.bandas[i] += k * (m.mind.bandas[i] / total - m.bandas[i]);
    m.fatiga    += k * (m.mind.fatiga100 / 100.0f - m.fatiga);
    m.carga     += k * (m.mind.carga100 / 100.0f - m.carga);
    m.meditCalc += k * (m.mind.meditCalc - m.meditCalc);
    m.hayBandas = true;
  }
  if (m.enlace != E_LISTO) return;

  m.ej.muestra(m.mind.meditacion, millis());
  agregarHistoria();
  bool antes = m.coherencia;
  m.coherencia = m.mind.atencion >= m.umbral && m.mind.meditacion >= m.umbral;

  Sesion &s = m.sesion;
  if (!s.activa) return;
  s.muestras++;
  s.sumaAtencion += m.mind.atencion;
  s.sumaMeditacion += m.mind.meditacion;
  if (m.coherencia) {
    // Cuenta al entrar; para contar otra hay que salir y volver
    if (!antes || s.racha == 0) s.coherencias++;
    s.enCoherencia++;
    s.racha++;
    if (s.racha > s.mejorRacha) s.mejorRacha = s.racha;
  } else {
    s.racha = 0;
  }
}

void atenderDiadema() {
  static uint32_t ultimoMensaje = 0, ultimaMuestra = 0;
  bool hay;
  portENTER_CRITICAL(&candado);
  hay = hayMind;
  hayMind = false;
  if (hay) m.mind = mindNuevo;
  portEXIT_CRITICAL(&candado);
  if (hay) ultimoMensaje = millis();

  Enlace e = calcularEnlace(ultimoMensaje);
  if (e != m.enlace) {
    m.enlace = e;
    redibujar = true;
  }
  if (e != E_LISTO) {
    m.coherencia = false;
    m.sesion.racha = 0;
  }
  if (e < E_SENAL_MALA) m.hayBandas = false;
  if (hay && m.mind.muestra != ultimaMuestra) {
    ultimaMuestra = m.mind.muestra;
    if (ultimaMuestra) nuevaMuestra();
    redibujar = true;
  }
}

// ── Ejercicio (Maszter) ─────────────────────────────────────────────────────

void alternarEjercicio() {
  m.aviso = nullptr;
  if (m.ej.activo()) m.ej.detener();
  else m.ej.iniciar(millis());
}

void borrarResultados() {
  if (m.ej.activo()) return;
  uint8_t muestras = m.ej.muestras;
  m.ej = Ejercicio();
  m.ej.muestras = muestras;
}

void atenderEjercicio() {
  Fase antes = m.ej.fase;
  uint32_t seg = (m.ej.restanteMs + 999) / 1000;
  m.ej.paso(!robotMoviendo(), millis());
  if (m.ej.luz != SIN_LUZ) {
    if (m.robotEnLinea) enviarRobot(O_NADA, m.ej.luz);
    m.ej.luz = SIN_LUZ;
  }
  if (m.ej.orden != O_NADA) {
    enviarRobot(m.ej.orden, SIN_LUZ);
    m.ej.orden = O_NADA;
  }
  if (m.ej.fase != antes) {
    redibujar = true;
    if (antes == EJ_RESULTADO)
      Serial.printf("PREGUNTA %u: A=%.1f (SD %.1f) B=%.1f (SD %.1f) %s\n", m.ej.pregunta, m.ej.a.media,
                    m.ej.a.desviacion(), m.ej.b.media, m.ej.b.desviacion(),
                    m.ej.respuestas[m.ej.pregunta] == RESP_SI ? "SI" : "NO");
    if (m.ej.fase == EJ_FIN) Serial.printf("ORDEN %u: %s\n", m.ej.ultimaOrden, nombreOrden(m.ej.ultimaOrden));
  } else if (m.pantalla == P_EJERCICIO && (m.ej.restanteMs + 999) / 1000 != seg) {
    redibujar = true;
  }
}

// Acerca los anillos poco a poco al valor nuevo
void animar(float &v, float destino) {
  float d = destino - v;
  if (fabsf(d) < 0.3f) { v = destino; return; }
  v += d * 0.25f;
  if (m.pantalla == P_MENTE) redibujar = true;
}

// ── Sesion ──────────────────────────────────────────────────────────────────

uint32_t inicioSesion = 0;

void alternarSesion() {
  Sesion &s = m.sesion;
  if (s.activa) {
    s.activa = false;
    s.hayResumen = true;
    Serial.printf("SESION seg=%lu coh=%u racha=%lu seg_coh=%lu muestras=%lu\n",
                  (unsigned long)s.segundos, s.coherencias, (unsigned long)s.mejorRacha,
                  (unsigned long)s.enCoherencia, (unsigned long)s.muestras);
  } else {
    s = {};
    s.activa = true;
    inicioSesion = millis();
  }
}

void actualizarSesion() {
  if (!m.sesion.activa) return;
  uint32_t seg = (millis() - inicioSesion) / 1000;
  if (seg == m.sesion.segundos) return;
  m.sesion.segundos = seg;
  if (m.pantalla == P_SESION) redibujar = true;
}

// ── Bateria del reloj (AXP2101) ─────────────────────────────────────────────

int leerPMU(uint8_t registro) {
  Wire.beginTransmission(PMU_ADDR);
  Wire.write(registro);
  if (Wire.endTransmission(false) != 0) return -1;
  if (Wire.requestFrom(PMU_ADDR, 1) != 1) return -1;
  return Wire.read();
}

void leerBateria() {
  static uint32_t ultima = 0;
  if (ultima && millis() - ultima < 5000) return;
  ultima = millis();

  int estado = leerPMU(0x00), carga = leerPMU(0x01), pct = leerPMU(0xA4);
  bool hay = estado >= 0 && (estado & 0x08) && pct >= 0 && pct <= 100;
  int8_t nuevo = hay ? pct : -1;
  bool cargando = hay && carga >= 0 && (carga >> 5) == 1;
  if (nuevo != m.bateria || cargando != m.cargando) redibujar = true;
  m.bateria = nuevo;
  m.cargando = cargando;
}

// ── Tactil ──────────────────────────────────────────────────────────────────

uint32_t ultimoToque = 0;
bool atenuada = false;

void ponerBrillo(uint8_t pct) { gfx->setBrightness(pct * 255 / 100); }

void iniciarTactil() {
  pinMode(TP_RESET, OUTPUT);
  digitalWrite(TP_RESET, LOW);
  delay(20);
  digitalWrite(TP_RESET, HIGH);
  delay(100);
  Wire.begin(IIC_SDA, IIC_SCL, 400000);
}

// Devuelve true si hay un dedo en la pantalla
bool leerTactil(int16_t &x, int16_t &y) {
  Wire.beginTransmission(TP_ADDR);
  Wire.write(0x02);  // numero de puntos, seguido de X e Y
  if (Wire.endTransmission(false) != 0) return false;
  if (Wire.requestFrom(TP_ADDR, 5) != 5) return false;

  uint8_t d[5];
  for (int i = 0; i < 5; i++) d[i] = Wire.read();
  uint8_t puntos = d[0] & 0x0F;
  if (puntos == 0 || puntos > 2) return false;
  x = ((d[1] & 0x0F) << 8) | d[2];
  y = ((d[3] & 0x0F) << 8) | d[4];
  return true;
}

void irA(int p) {
  m.pantalla = (Pantalla)p;
  redibujar = true;
}

void cambiarPagina(int paso) {
  if (m.pantalla == P_MENU) return;
  irA((m.pantalla + paso + NUM_PAGINAS) % NUM_PAGINAS);
}

void ajustar(uint8_t &valor, int paso, int minimo, int maximo, const char *clave) {
  valor = constrain(valor + paso, minimo, maximo);
  memoria.putUChar(clave, valor);
}

void ejecutar(Accion a) {
  if (a >= A_IR && a < A_IR + NUM_PAGINAS) { irA(a - A_IR); return; }
  if (a >= A_ORDEN) { ordenManual(a - A_ORDEN); return; }
  switch (a) {
    case A_MENU:         irA(P_MENU); break;
    case A_ANTERIOR:     cambiarPagina(-1); break;
    case A_SIGUIENTE:    cambiarPagina(1); break;
    case A_SESION:       alternarSesion(); break;
    case A_EJERCICIO:    alternarEjercicio(); break;
    case A_BORRAR:       borrarResultados(); break;
    case A_MUESTRAS_MENOS: ajustar(m.ej.muestras, -1, MUESTRAS_MIN, MUESTRAS_MAX, "muestras"); break;
    case A_MUESTRAS_MAS:   ajustar(m.ej.muestras, 1, MUESTRAS_MIN, MUESTRAS_MAX, "muestras"); break;
    case A_UMBRAL_MENOS: ajustar(m.umbral, -5, UMBRAL_MIN, UMBRAL_MAX, "umbral"); break;
    case A_UMBRAL_MAS:   ajustar(m.umbral, 5, UMBRAL_MIN, UMBRAL_MAX, "umbral"); break;
    case A_BRILLO_MENOS: ajustar(m.brillo, -10, 20, 100, "brillo"); ponerBrillo(m.brillo); break;
    case A_BRILLO_MAS:   ajustar(m.brillo, 10, 20, 100, "brillo"); ponerBrillo(m.brillo); break;
    default: break;
  }
}

// La accion ocurre al levantar el dedo: asi se distingue tocar de deslizar
void atenderTactil() {
  static bool tocando = false, ignorar = false;
  static int16_t x0, y0, x1, y1;
  static uint8_t sinDedo = 0;
  int16_t x, y;

  if (leerTactil(x, y)) {
    ultimoToque = millis();
    sinDedo = 0;
    if (!tocando) {
      tocando = true;
      x0 = x; y0 = y;
      ignorar = atenuada;  // el primer toque solo devuelve el brillo
      if (atenuada) { atenuada = false; ponerBrillo(m.brillo); }
      if (tocar(m, x, y) == A_ORDEN + O_PARAR) {  // Parar no espera a soltar el dedo
        ordenManual(O_PARAR);
        ignorar = true;
      }
      if (!ignorar) { m.dedoX = x; m.dedoY = y; redibujar = true; }
    }
    x1 = x; y1 = y;
    if (m.dedoX >= 0 && (abs(x1 - x0) > 30 || abs(y1 - y0) > 30)) {
      m.dedoX = -1;        // ya es un deslizamiento: se suelta el boton
      redibujar = true;
    }
  } else if (tocando && ++sinDedo >= 2) {  // dos lecturas, por si falla una
    tocando = false;
    m.dedoX = -1;
    redibujar = true;
    int dx = x1 - x0, dy = y1 - y0;
    if (ignorar) return;
    if (abs(dx) > 70 && abs(dx) > 2 * abs(dy)) cambiarPagina(dx < 0 ? 1 : -1);
    else if (abs(dx) <= 30 && abs(dy) <= 30) ejecutar(tocar(m, x0, y0));
  }

  if (m.ej.activo() || robotMoviendo()) ultimoToque = millis();  // no atenuar en uso
  if (!atenuada && millis() - ultimoToque > ATENUAR_MS && m.brillo > BRILLO_TENUE) {
    atenuada = true;
    ponerBrillo(BRILLO_TENUE);
  }
}

// ── Arranque ────────────────────────────────────────────────────────────────

void detener(const char *motivo) {
  gfx->fillScreen(0x0000);
  gfx->setTextColor(0xF800);
  gfx->setTextSize(3);
  gfx->setCursor(40, 230);
  gfx->print(motivo);
  while (true) { Serial.println(motivo); delay(1000); }
}

void setup() {
  Serial.begin(115200);
  delay(200);
  Serial.println("\n=== Amoleds3orugabasz (reloj AMOLED) ===");
  seqRobot = esp_random();  // para que el robot no confunda ordenes de antes de reiniciar

  if (!gfx->begin()) Serial.println("Error iniciando la pantalla");
  iniciarTactil();

  lienzo.px = (uint16_t *)ps_malloc(ANCHO * ALTO * sizeof(uint16_t));
  if (!lienzo.px) detener("Error de PSRAM");

  memoria.begin("mindreloj", false);
  m.umbral = constrain(memoria.getUChar("umbral", 60), UMBRAL_MIN, UMBRAL_MAX);
  m.brillo = constrain(memoria.getUChar("brillo", 80), 20, 100);
  m.ej.muestras = constrain(memoria.getUChar("muestras", 7), MUESTRAS_MIN, MUESTRAS_MAX);
  m.pantalla = P_MENTE;
  m.enlace = E_SIN_PUENTE;
  m.mind.malaSenal = 200;
  m.mind.bateria = BATERIA_SIN_DATO;
  m.bateria = -1;
  m.dedoX = -1;
  ponerBrillo(m.brillo);

  WiFi.mode(WIFI_STA);
  WiFi.disconnect();
  WiFi.setSleep(false);  // radio siempre atenta a los mensajes
  esp_wifi_set_channel(CANAL, WIFI_SECOND_CHAN_NONE);
  Serial.print("MAC del reloj: ");
  Serial.println(WiFi.macAddress());

  if (esp_now_init() != ESP_OK) detener("Error ESP-NOW");
  esp_now_register_recv_cb(alRecibir);
  esp_now_peer_info_t peer = {};
  memcpy(peer.peer_addr, macRobot, 6);
  if (esp_now_add_peer(&peer) != ESP_OK) Serial.println("Error anadiendo el robot");
  ultimoToque = millis();
}

void loop() {
  static uint32_t ultimoCuadro = 0, ultimoInforme = 0;

  atenderTactil();
  atenderDiadema();
  atenderRobot();
  atenderEjercicio();
  actualizarSesion();
  leerBateria();

  if (millis() - ultimoCuadro >= CUADRO_MS) {
    ultimoCuadro = millis();
    bool ok = m.enlace == E_LISTO;
    animar(m.atencion, ok ? m.mind.atencion : 0);
    animar(m.meditacion, ok ? m.mind.meditacion : 0);
    if (redibujar) {
      redibujar = false;
      dibujar(lienzo, m);
      gfx->draw16bitRGBBitmap(0, 0, lienzo.px, ANCHO, ALTO);
    }
  }

  if (millis() - ultimoInforme >= 2000) {
    ultimoInforme = millis();
    Serial.printf("enlace=%u senal=%u ATT=%u MED=%u seq=%lu bat=%d robot=%d\n", m.enlace, m.mind.malaSenal,
                  m.mind.atencion, m.mind.meditacion, (unsigned long)m.mind.seq, m.bateria, m.robotEnLinea ? m.robot.estado : -1);
  }
  delay(10);
}
