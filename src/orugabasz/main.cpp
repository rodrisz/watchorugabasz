#include <Arduino.h>
#include <WiFi.h>
#include <esp_now.h>
#include <Adafruit_NeoPixel.h>

/*
 * orugabasz — XIAO ESP32-C3 (Seeed Studio)
 * FCC ID: Z4T-XIAOESP32C3
 *
 * Comunicacion BIDIRECCIONAL via ESP-NOW con el T-Watch.
 *   - Recibe comando del T-Watch (ON/OFF)
 *   - Controla el LED integrado y la tira de 16 LEDs WS2812B
 *   - Responde con ACK al T-Watch confirmando accion
 *
 * Al arrancar imprime su MAC address por Serial. Copia esa MAC
 * y pegala en lilyorugabasz/main.cpp en el array xiaoMac[].
 */

// LED integrado del XIAO ESP32-C3 en GPIO10 (activo BAJO)
#define LED_PIN 10

// Motores (DRV8835 PHASE/ENABLE): se dejan en bajo para que no se muevan
#define DER_PWM     2   // D0 -> AENBL
#define DER_PHASE   3   // D1 -> APHASE
#define IZQ_PWM     4   // D2 -> BENBL
#define IZQ_PHASE   5   // D3 -> BPHASE

// Buzzer en D6, activo en bajo
#define BUZZER      21

// Tira WS2812B (datos en D7, alimentada con 5 V del buck)
#define LEDS_PIN    20
#define NUM_LEDS    16
#define BRILLO      40  // de 255 (limita la corriente)
#define PASO_MS     30  // retardo entre LEDs al encender

// Distribucion en el techo (vista desde atras del robot, mirando al frente):
//   delante: 0 (esquina izquierda) -> 7 (esquina derecha)
//   atras:   8 (esquina derecha)   -> 15 (esquina izquierda)

// Respiracion: 4 LEDs centrales de atras (mismo ritmo que el Crawler)
#define RESP_PRIMERO   10
#define RESP_CANTIDAD  4
#define RESP_MS        30
#define RESP_PASO      5

Adafruit_NeoPixel tira(NUM_LEDS, LEDS_PIN, NEO_GRB + NEO_KHZ800);

// Comandos que llegan desde el T-Watch
#define CMD_LED_ON  1
#define CMD_LED_OFF 0

// Tipos de respuesta que enviamos al T-Watch
#define ACK_OK       1
#define ACK_ERROR    0

typedef struct __attribute__((packed)) {
  uint8_t comando;
  uint32_t contador;
} MensajeOruga;

typedef struct __attribute__((packed)) {
  uint8_t ack;           // ACK_OK / ACK_ERROR
  uint8_t comandoEco;    // repetimos el comando recibido
  uint32_t contadorEco;  // repetimos el contador
  uint8_t estadoLed;     // 1 = encendido, 0 = apagado
} RespuestaOruga;

MensajeOruga mensajeRecibido;
RespuestaOruga respuesta;

uint8_t macTwatch[6];
bool peerTwatchAnadido = false;
volatile uint8_t estadoLedActual = 0;  // lo escribe ESP-NOW, lo lee loop()

void anadirPeerTwatch(const uint8_t *mac) {
  if (peerTwatchAnadido) return;

  memcpy(macTwatch, mac, 6);

  esp_now_peer_info_t peer = {};
  memcpy(peer.peer_addr, macTwatch, 6);
  peer.channel = 0;
  peer.encrypt = false;

  if (esp_now_add_peer(&peer) == ESP_OK) {
    peerTwatchAnadido = true;
    Serial.printf("Peer T-Watch anadido: %02X:%02X:%02X:%02X:%02X:%02X\n",
                  mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);
  } else {
    Serial.println("Error anadiendo peer T-Watch");
  }
}

void onDataSent(const uint8_t *mac, esp_now_send_status_t status) {
  Serial.printf("ACK enviado -> %s\n",
                status == ESP_NOW_SEND_SUCCESS ? "OK" : "FALLO");
}

void onDataRecv(const uint8_t *mac, const uint8_t *data, int len) {
  if (len != sizeof(MensajeOruga)) {
    Serial.printf("Tamano inesperado: %d bytes\n", len);
    return;
  }

  memcpy(&mensajeRecibido, data, sizeof(mensajeRecibido));

  Serial.printf("Recibido desde %02X:%02X:%02X:%02X:%02X:%02X — cmd=%u #%lu\n",
                mac[0], mac[1], mac[2], mac[3], mac[4], mac[5],
                mensajeRecibido.comando, (unsigned long)mensajeRecibido.contador);

  // Ejecutar accion
  uint8_t ackStatus = ACK_OK;
  if (mensajeRecibido.comando == CMD_LED_ON) {
    digitalWrite(LED_PIN, LOW);
    estadoLedActual = 1;
    Serial.println("LED ON");
  } else if (mensajeRecibido.comando == CMD_LED_OFF) {
    digitalWrite(LED_PIN, HIGH);
    estadoLedActual = 0;
    Serial.println("LED OFF");
  } else {
    ackStatus = ACK_ERROR;
    Serial.println("Comando desconocido");
  }

  // Aprender MAC del T-Watch si aun no la tenemos
  anadirPeerTwatch(mac);

  // Enviar respuesta de vuelta
  respuesta.ack = ackStatus;
  respuesta.comandoEco = mensajeRecibido.comando;
  respuesta.contadorEco = mensajeRecibido.contador;
  respuesta.estadoLed = estadoLedActual;

  if (peerTwatchAnadido) {
    esp_err_t r = esp_now_send(macTwatch, (uint8_t *)&respuesta, sizeof(respuesta));
    if (r != ESP_OK) {
      Serial.printf("Error enviando ACK: %d\n", r);
    }
  }
}

void setup() {
  // Lo primero: motores parados y buzzer callado
  const uint8_t pinesMotor[] = {DER_PWM, DER_PHASE, IZQ_PWM, IZQ_PHASE};
  for (uint8_t pin : pinesMotor) {
    digitalWrite(pin, LOW);
    pinMode(pin, OUTPUT);
  }
  digitalWrite(BUZZER, HIGH);
  pinMode(BUZZER, OUTPUT);

  Serial.begin(115200);
  delay(500);

  pinMode(LED_PIN, OUTPUT);
  digitalWrite(LED_PIN, HIGH);  // apagado al inicio

  tira.begin();
  tira.setBrightness(BRILLO);
  tira.show();  // apaga la tira

  WiFi.mode(WIFI_STA);
  WiFi.disconnect();

  Serial.println();
  Serial.println("=== orugabasz (XIAO ESP32-C3) ===");
  Serial.print("MAC de este XIAO: ");
  Serial.println(WiFi.macAddress());
  Serial.println("Copia esta MAC en lilyorugabasz/main.cpp");

  if (esp_now_init() != ESP_OK) {
    Serial.println("Error iniciando ESP-NOW");
    while (true) delay(1000);
  }

  esp_now_register_recv_cb(onDataRecv);
  esp_now_register_send_cb(onDataSent);

  Serial.println("ESP-NOW listo. Bidireccional. Esperando comandos...");
}

// La tira se actualiza aqui y no en onDataRecv, para no frenar ESP-NOW
void actualizarTira(bool encendida) {
  if (!encendida) {
    tira.clear();
    tira.show();
    return;
  }
  for (int i = 0; i < NUM_LEDS; i++) {
    tira.setPixelColor(i, tira.Color(0, 255, 0));
    tira.show();
    delay(PASO_MS);
  }
}

// Sube y baja el brillo azul sin usar delay
void efectoRespiracion() {
  static uint32_t ultimo = 0;
  static int brillo = 0;
  static int paso = RESP_PASO;

  if (millis() - ultimo < RESP_MS) return;
  ultimo = millis();

  brillo += paso;
  if (brillo >= 255) {
    brillo = 255;
    paso = -RESP_PASO;
  } else if (brillo <= 0) {
    brillo = 0;
    paso = RESP_PASO;
  }

  tira.fill(tira.Color(0, 0, brillo), RESP_PRIMERO, RESP_CANTIDAD);
  tira.show();
}

void loop() {
  static uint8_t estadoTira = 0;
  uint8_t estado = estadoLedActual;
  if (estado != estadoTira) {
    estadoTira = estado;
    actualizarTira(estado);
  }
  if (estadoTira) efectoRespiracion();
  delay(10);
}
