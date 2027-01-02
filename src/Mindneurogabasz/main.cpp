/*
 * Mindneurogabasz — ESP32-WROOM-32 (Teyleten D1 Mini ESP32)
 * MAC de esta placa: 94:B5:55:2B:FE:D4
 *
 *   MindWave --Bluetooth clasico--> ESTE ESP32 --ESP-NOW--> reloj Amoleds3orugabasz
 *
 * Solo decodifica la diadema y reenvia los datos. La coherencia, las sesiones y
 * el robot los maneja el reloj. La decodificacion viene de
 * Mindcoherenciasz/src_original.
 *
 * LED azul (GPIO2): parpadea buscando la diadema, fijo cuando esta conectada.
 */
#include <Arduino.h>
#include <WiFi.h>
#include <esp_now.h>
#include <esp_wifi.h>
#include "BluetoothSerial.h"
#include "mind_protocolo.h"

#if !defined(CONFIG_BT_ENABLED) || !defined(CONFIG_BT_SPP_ENABLED)
  #error "Hace falta Bluetooth clasico (SPP): usar un ESP32 clasico, no S3 ni C3"
#endif

SET_LOOP_TASK_STACK_SIZE(16 * 1024);  // el Bluetooth necesita mas pila

#define PIN_LED          2        // activo en bajo
#define CANAL            1        // el mismo del reloj y de orugabasz
#define ENVIO_MS         250
#define REINTENTO_MS     8000
#define SIN_DATOS_MS     15000

uint8_t macMindwave[6] = { 0xA4, 0xDA, 0x32, 0x6F, 0xEE, 0xBA };
uint8_t macReloj[6]    = { 0x3C, 0xDC, 0x75, 0x6F, 0xC8, 0xB8 };

BluetoothSerial SerialBT;
volatile bool btConectado = false;
uint32_t ultimoPaquete = 0;
uint32_t totalPaquetes = 0;

volatile uint32_t enviosOk = 0, enviosFallo = 0;

// "lectura" es de la tarea que lee el Bluetooth. "publicado" es la copia que
// lee la tarea de envio, protegida con el candado.
MsgMind lectura, publicado;
portMUX_TYPE candado = portMUX_INITIALIZER_UNLOCKED;

void publicar() {
  portENTER_CRITICAL(&candado);
  publicado = lectura;
  portEXIT_CRITICAL(&candado);
}

void borrarLectura() {
  lectura = {};
  lectura.marca = MARCA_MIND;
  lectura.version = VERSION_MIND;
  lectura.bt = BT_BUSCANDO;
  lectura.malaSenal = 200;
  lectura.bateria = BATERIA_SIN_DATO;
}

// ── Decodificacion ThinkGear ────────────────────────────────────────────────

#define TG_SYNC        0xAA
#define TG_EXCODE      0x55
#define TG_BATERIA     0x01   // 0..127, solo en algunos modelos
#define TG_MALA_SENAL  0x02
#define TG_ATENCION    0x04
#define TG_MEDITACION  0x05
#define TG_PARPADEO    0x16
#define TG_BANDAS      0x83   // 8 bandas x 3 bytes

enum EstadoParser { ESPERA_SYNC1, ESPERA_SYNC2, ESPERA_LARGO, LEE_DATOS, ESPERA_SUMA };
EstadoParser parser = ESPERA_SYNC1;
uint8_t datos[170];
uint8_t largo = 0, indice = 0, suma = 0;

void calcularIndices() {
  float theta = lectura.bandas[THETA];
  float alfa  = (float)lectura.bandas[ALFA_BAJA] + lectura.bandas[ALFA_ALTA];
  float beta  = (float)lectura.bandas[BETA_BAJA] + lectura.bandas[BETA_ALTA];

  float fatiga = beta > 0 ? (theta + alfa) / beta : 0;
  float carga  = alfa > 0 ? beta / alfa : 0;
  lectura.fatiga100 = (uint16_t)min(fatiga * 100.0f, 65535.0f);
  lectura.carga100  = (uint16_t)min(carga * 100.0f, 65535.0f);
  lectura.meditCalc = beta > 0 ? (uint8_t)constrain((int)min(fatiga * 12.5f, 1000.0f), 1, 100) : 0;
}

// Devuelve true si el paquete traia algo mas que onda cruda
bool decodificar(const uint8_t *p, uint8_t n) {
  bool util = false;
  uint8_t i = 0;
  while (i < n) {
    while (i < n && p[i] == TG_EXCODE) i++;
    if (i >= n) break;
    uint8_t codigo = p[i++];
    if (i >= n) break;

    if (codigo < 0x80) {
      uint8_t v = p[i++];
      switch (codigo) {
        case TG_BATERIA:    lectura.bateria = min(v, (uint8_t)127) * 100 / 127; util = true; break;
        case TG_MALA_SENAL: lectura.malaSenal = v; util = true; break;
        case TG_ATENCION:   lectura.atencion = min(v, (uint8_t)100); lectura.muestra++; util = true; break;
        case TG_MEDITACION: lectura.meditacion = min(v, (uint8_t)100); util = true; break;
        case TG_PARPADEO:   lectura.parpadeo = v; lectura.parpadeos++; util = true; break;
      }
    } else {
      uint8_t lv = p[i++];
      if (i + lv > n) break;
      if (codigo == TG_BANDAS && lv == 24) {
        for (uint8_t b = 0; b < NUM_BANDAS; b++) {
          const uint8_t *q = &p[i + b * 3];
          lectura.bandas[b] = ((uint32_t)q[0] << 16) | ((uint32_t)q[1] << 8) | q[2];
        }
        calcularIndices();
        util = true;
      }
      i += lv;
    }
  }
  return util;
}

void procesarByte(uint8_t b) {
  switch (parser) {
    case ESPERA_SYNC1:
      if (b == TG_SYNC) parser = ESPERA_SYNC2;
      break;
    case ESPERA_SYNC2:
      parser = (b == TG_SYNC) ? ESPERA_LARGO : ESPERA_SYNC1;
      break;
    case ESPERA_LARGO:
      if (b == TG_SYNC) break;                       // otro byte de sincronismo
      if (b > 169) { parser = ESPERA_SYNC1; break; }
      largo = b;
      indice = 0;
      suma = 0;
      parser = largo ? LEE_DATOS : ESPERA_SUMA;
      break;
    case LEE_DATOS:
      datos[indice++] = b;
      suma += b;
      if (indice >= largo) parser = ESPERA_SUMA;
      break;
    case ESPERA_SUMA:
      if (b == (uint8_t)~suma) {
        ultimoPaquete = millis();
        totalPaquetes++;
        if (decodificar(datos, largo)) publicar();
      } else {
        lectura.errores++;
      }
      parser = ESPERA_SYNC1;
      break;
  }
}

// ── Bluetooth ───────────────────────────────────────────────────────────────

void eventoBT(esp_spp_cb_event_t evento, esp_spp_cb_param_t *param) {
  if (evento == ESP_SPP_CLOSE_EVT) btConectado = false;
}

void conectarMindwave() {
  static uint32_t ultimoIntento = 0, intentos = 0;
  if (intentos && millis() - ultimoIntento < REINTENTO_MS) return;
  intentos++;
  Serial.printf("[BT] Buscando la diadema, intento %lu\n", (unsigned long)intentos);

  // connect() bloquea varios segundos; el envio al reloj sigue en su tarea
  bool ok = SerialBT.connect(macMindwave, 0, ESP_SPP_SEC_NONE, ESP_SPP_ROLE_MASTER);
  ultimoIntento = millis();
  if (!ok) {
    Serial.println("[BT] Sin respuesta");
    return;
  }

  Serial.println("[BT] Diadema conectada");
  borrarLectura();
  lectura.bt = BT_CONECTADO;
  publicar();
  parser = ESPERA_SYNC1;
  ultimoPaquete = millis();
  totalPaquetes = 0;
  btConectado = true;
}

// ── ESP-NOW ─────────────────────────────────────────────────────────────────

void alEnviar(const uint8_t *mac, esp_now_send_status_t estado) {
  if (estado == ESP_NOW_SEND_SUCCESS) enviosOk++; else enviosFallo++;
}

// Tarea aparte: el reloj sabe que el puente vive aunque connect() este bloqueado
void tareaEnvio(void *) {
  uint32_t seq = 0;
  for (;;) {
    MsgMind m;
    portENTER_CRITICAL(&candado);
    m = publicado;
    portEXIT_CRITICAL(&candado);
    m.seq = ++seq;
    esp_now_send(macReloj, (const uint8_t *)&m, sizeof(m));

    bool encender = btConectado || (seq & 1);
    digitalWrite(PIN_LED, encender ? LOW : HIGH);
    vTaskDelay(pdMS_TO_TICKS(ENVIO_MS));
  }
}

void detener(const char *motivo) {
  Serial.println(motivo);
  while (true) delay(1000);
}

void setup() {
  Serial.begin(115200);
  delay(200);
  digitalWrite(PIN_LED, HIGH);
  pinMode(PIN_LED, OUTPUT);
  Serial.println("\n=== Mindneurogabasz (MindWave -> reloj AMOLED) ===");

  borrarLectura();
  publicar();

  // El ahorro de energia del WiFi se deja activo: es obligatorio para que
  // WiFi y Bluetooth compartan la radio.
  WiFi.mode(WIFI_STA);
  WiFi.disconnect();
  esp_wifi_set_channel(CANAL, WIFI_SECOND_CHAN_NONE);
  Serial.print("MAC de esta placa: ");
  Serial.println(WiFi.macAddress());

  if (esp_now_init() != ESP_OK) detener("Error iniciando ESP-NOW");
  esp_now_register_send_cb(alEnviar);
  esp_now_peer_info_t peer = {};
  memcpy(peer.peer_addr, macReloj, 6);
  if (esp_now_add_peer(&peer) != ESP_OK) detener("Error anadiendo el reloj");

  // Orden obligatorio en este core: begin, setPin, callback
  if (!SerialBT.begin("Mindneurogabasz", true)) detener("Error iniciando Bluetooth");
  SerialBT.setPin("0000");
  SerialBT.register_callback(eventoBT);

  xTaskCreatePinnedToCore(tareaEnvio, "envio", 4096, nullptr, 2, nullptr, 1);
}

void informe() {
  static uint32_t ultimo = 0;
  if (millis() - ultimo < 1000) return;
  ultimo = millis();
  Serial.printf("BT:%s senal=%u ATT=%u MED=%u bat=%d pkts=%lu err=%lu | reloj ok=%lu fallo=%lu\n",
                btConectado ? "OK" : "--", lectura.malaSenal, lectura.atencion, lectura.meditacion,
                lectura.bateria == BATERIA_SIN_DATO ? -1 : lectura.bateria,
                (unsigned long)totalPaquetes, (unsigned long)lectura.errores,
                (unsigned long)enviosOk, (unsigned long)enviosFallo);
}

void loop() {
  if (btConectado) {
    while (SerialBT.available()) procesarByte((uint8_t)SerialBT.read());
    if (millis() - ultimoPaquete > SIN_DATOS_MS) {
      Serial.println("[BT] 15 s sin datos, se reconecta");
      SerialBT.disconnect();
      btConectado = false;
    }
  } else {
    if (lectura.bt != BT_BUSCANDO) {   // se acaba de perder la conexion
      Serial.println("[BT] Diadema desconectada");
      borrarLectura();
      publicar();
    }
    conectarMindwave();
  }
  informe();
  delay(5);
}
