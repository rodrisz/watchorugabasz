#include <Arduino.h>
#include <WiFi.h>
#include <esp_now.h>
#include <esp_wifi.h>
#include <Preferences.h>
#include "movimiento.h"
#include "luces.h"
#include "sonido.h"

/*
 * orugabasz — XIAO ESP32-C3, MAC A0:76:4E:44:E8:80
 *
 * Hace lo que hacia 02_crawler: recibe del reloj (Amoleds3orugabasz) las
 * ordenes 0..7 del Maszter y los codigos de etapa para las luces, se mueve la
 * distancia elegida contando pulsos, suena y avisa cuando termina.
 *
 *   crawler                      orugabasz
 *   servos                       diferencia entre las dos orugas
 *   7 o 3 pulsos (10 / 4.3 cm)   10 o 5 cm
 *   servo a 35 o 17 grados       curva de 60 o 30 grados
 */

uint8_t macReloj[6] = { 0x3C, 0xDC, 0x75, 0x6F, 0xC8, 0xB8 };

#define CANAL          1
#define AVANCE_LARGO   10   // cm
#define AVANCE_CORTO   5
#define GIRO_GRANDE    60   // grados
#define GIRO_PEQUENO   30
#define INVERTIDOS     0    // de fabrica: ninguna (comprobado en el robot 2027-01-02)
#define PRUEBA_MM      20   // recorrido al probar una sola oruga
#define PULSOS_POR_MM  18.94f  // 2083 pulsos por vuelta, polea de 35 mm

// Motores (DRV8835 PHASE/ENABLE) y encoders, en el orden de Lado: IZQ, DER
const uint8_t PIN_PWM[2]   = { 4, 2 };   // D2 BENBL, D0 AENBL
const uint8_t PIN_PHASE[2] = { 5, 3 };   // D3 BPHASE, D1 APHASE
const uint8_t PIN_HALL[2]  = { 7, 6 };   // D5, D4

Movimiento mov;
Luces luces;
Sonido sonido;
Preferences memoria;
QueueHandle_t ordenes;

uint8_t avanceCm = AVANCE_LARGO, giroGrados = GIRO_GRANDE;
uint8_t invertidos = INVERTIDOS;        // bit 0 izquierda, bit 1 derecha
uint32_t ultimaSeq = 0;
volatile uint32_t pulsos[2] = { 0, 0 };

void IRAM_ATTR pulsoIzq() { pulsos[IZQ]++; }
void IRAM_ATTR pulsoDer() { pulsos[DER]++; }

// ── Motores ─────────────────────────────────────────────────────────────────

void aplicarMotores() {
  for (int i = 0; i < 2; i++) {
    bool invertido = invertidos & (1 << i);
    digitalWrite(PIN_PHASE[i], mov.atras[i] != invertido);
    ledcWrite(i, (uint32_t)mov.pwm[i]);
  }
}

void mover(float izq, float der) {
  pulsos[IZQ] = pulsos[DER] = 0;
  mov.iniciar(izq, der, millis());
}

void actualizarMotores() {
  static uint32_t ultimo = 0;
  if (mov.estado != R_MOVIENDO || millis() - ultimo < 20) return;
  ultimo = millis();
  mov.paso(pulsos[IZQ] / PULSOS_POR_MM, pulsos[DER] / PULSOS_POR_MM, millis());
  aplicarMotores();
  if (mov.estado == R_MOVIENDO) return;
  sonido.tocar(mov.estado == R_QUIETO ? S_LARGO : S_ESPECIAL);
  Serial.printf("Fin: estado=%u izq=%lu der=%lu pulsos\n", mov.estado,
                (unsigned long)pulsos[IZQ], (unsigned long)pulsos[DER]);
}

// ── Mensajes ────────────────────────────────────────────────────────────────

void alRecibir(const uint8_t *mac, const uint8_t *datos, int len) {
  if (len != sizeof(MsgOrden) || memcmp(mac, macReloj, 6) != 0) return;
  MsgOrden m;
  memcpy(&m, datos, sizeof(m));
  if (m.marca == MARCA_ORDEN && m.version == VERSION_ORUGA) xQueueSend(ordenes, &m, 0);
}

void enviarEstado() {
  MsgEstado e = {};
  e.marca = MARCA_ESTADO;
  e.version = VERSION_ORUGA;
  e.eco = ultimaSeq;
  e.estado = mov.estado;
  e.avanceCm = avanceCm;
  e.giroGrados = giroGrados;
  e.invertidos = invertidos;
  e.pulsosIzq = pulsos[IZQ];
  e.pulsosDer = pulsos[DER];
  esp_now_send(macReloj, (uint8_t *)&e, sizeof(e));
}

void invertir(Lado lado) {
  invertidos ^= 1 << lado;
  memoria.putUChar("invertidos", invertidos);
  sonido.tocar(S_DOBLE);
}

void ejecutar(uint8_t orden) {
  if (orden == O_NADA) return;
  Serial.printf("Orden %u\n", orden);
  if (orden == O_PARAR) {
    mov.parar();
    aplicarMotores();
    return;
  }
  if (mov.estado == R_MOVIENDO) return;  // en marcha solo se atiende PARAR

  float izq, der;
  switch (orden) {
    case O_GRADOS:
      giroGrados = giroGrados == GIRO_GRANDE ? GIRO_PEQUENO : GIRO_GRANDE;
      sonido.tocar(S_DOBLE);
      break;
    case O_DISTANCIA:
      avanceCm = avanceCm == AVANCE_LARGO ? AVANCE_CORTO : AVANCE_LARGO;
      sonido.tocar(S_TRIPLE);
      break;
    case O_PROBAR_IZQ:   mover(PRUEBA_MM, 0); break;
    case O_PROBAR_DER:   mover(0, PRUEBA_MM); break;
    case O_INVERTIR_IZQ: invertir(IZQ); break;
    case O_INVERTIR_DER: invertir(DER); break;
    default:
      if (!distancias(orden, avanceCm * 10.0f, giroGrados, izq, der)) return;
      sonido.tocar(S_CORTO);
      mover(izq, der);
  }
  luces.ajustes(avanceCm == AVANCE_LARGO, giroGrados == GIRO_GRANDE);
}

void atenderOrdenes() {
  MsgOrden m;
  while (xQueueReceive(ordenes, &m, 0)) {
    if (m.seq != ultimaSeq) {  // si es un reintento, solo se vuelve a confirmar
      ultimaSeq = m.seq;
      if (m.luz != SIN_LUZ) {
        luces.etapa(m.luz);
        if (m.luz == L_FIN_A || m.luz == L_FIN_B || (m.luz >= L_1_SI && m.luz != L_PREGUNTA_3 && m.luz != L_REPETIR))
          sonido.tocar(S_CORTO);
      }
      ejecutar(m.orden);
    }
    enviarEstado();
  }
}

// ── Arranque ────────────────────────────────────────────────────────────────

void setup() {
  // Lo primero: motores parados y buzzer callado
  for (int i = 0; i < 2; i++) {
    digitalWrite(PIN_PWM[i], LOW);
    pinMode(PIN_PWM[i], OUTPUT);
    digitalWrite(PIN_PHASE[i], LOW);
    pinMode(PIN_PHASE[i], OUTPUT);
    ledcSetup(i, 20000, 8);
    ledcAttachPin(PIN_PWM[i], i);
    ledcWrite(i, 0);
    pinMode(PIN_HALL[i], INPUT_PULLUP);
  }
  sonido.iniciar();
  attachInterrupt(digitalPinToInterrupt(PIN_HALL[IZQ]), pulsoIzq, RISING);
  attachInterrupt(digitalPinToInterrupt(PIN_HALL[DER]), pulsoDer, RISING);

  Serial.begin(115200);
  Serial.setTxTimeoutMs(0);  // sin PC conectado, imprimir no debe frenar el control

  memoria.begin("orugabasz", false);
  invertidos = memoria.getUChar("invertidos", INVERTIDOS) & 3;
  luces.iniciar();
  luces.ajustes(true, true);

  ordenes = xQueueCreate(8, sizeof(MsgOrden));
  WiFi.mode(WIFI_STA);
  WiFi.disconnect();
  WiFi.setSleep(false);
  esp_wifi_set_channel(CANAL, WIFI_SECOND_CHAN_NONE);
  Serial.printf("\n=== orugabasz === MAC %s\n", WiFi.macAddress().c_str());

  if (esp_now_init() != ESP_OK) {
    Serial.println("Error iniciando ESP-NOW");
    delay(2000);
    ESP.restart();
  }
  esp_now_register_recv_cb(alRecibir);
  esp_now_peer_info_t peer = {};
  memcpy(peer.peer_addr, macReloj, 6);
  if (esp_now_add_peer(&peer) != ESP_OK) Serial.println("Error anadiendo el reloj");
}

void loop() {
  static uint32_t ultimoAviso = 0;
  static uint8_t estadoAvisado = 255;

  atenderOrdenes();
  actualizarMotores();
  bool moviendo = mov.estado == R_MOVIENDO;
  luces.actualizar(moviendo);
  sonido.actualizar();

  if (mov.estado != estadoAvisado || millis() - ultimoAviso >= (moviendo ? 200 : 500)) {
    estadoAvisado = mov.estado;
    ultimoAviso = millis();
    enviarEstado();
  }
  delay(2);
}
