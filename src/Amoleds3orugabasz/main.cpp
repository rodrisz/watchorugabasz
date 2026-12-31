#include <Arduino.h>
#include <Wire.h>
#include <WiFi.h>
#include <esp_now.h>
#include <Arduino_GFX_Library.h>

/*
 * Amoleds3orugabasz — Waveshare ESP32-S3-Touch-AMOLED-2.06
 * MAC de este reloj: 3C:DC:75:6F:C8:B8
 *
 * Version de lilyorugabasz para el reloj AMOLED.
 * Comunicacion BIDIRECCIONAL via ESP-NOW con el XIAO ESP32-C3 (orugabasz).
 *   - Botones tactiles ON/OFF envian comando al XIAO
 *   - Recibe ACK del XIAO y lo muestra en pantalla
 */

// MAC del XIAO ESP32-C3 (orugabasz)
uint8_t xiaoMac[6] = { 0xA0, 0x76, 0x4E, 0x44, 0xE8, 0x80 };

// ── Pines (ejemplos oficiales de Waveshare) ──
#define LCD_SDIO0   4
#define LCD_SDIO1   5
#define LCD_SDIO2   6
#define LCD_SDIO3   7
#define LCD_SCLK    11
#define LCD_CS      12
#define LCD_RESET   8
#define LCD_WIDTH   410
#define LCD_HEIGHT  502

#define IIC_SDA     15
#define IIC_SCL     14
#define TP_RESET    9
#define TP_ADDR     0x38  // FT3168

#define NEGRO     0x0000
#define BLANCO    0xFFFF
#define ROJO      0xF800
#define VERDE     0x03E0
#define NARANJA   0xFD20
#define CIAN      0x07FF
#define VERDELIMA 0xAFE5

#define CMD_LED_ON  1
#define CMD_LED_OFF 0

#define ACK_OK    1
#define ACK_ERROR 0

typedef struct __attribute__((packed)) {
  uint8_t comando;
  uint32_t contador;
} MensajeOruga;

typedef struct __attribute__((packed)) {
  uint8_t ack;
  uint8_t comandoEco;
  uint32_t contadorEco;
  uint8_t estadoLed;
} RespuestaOruga;

Arduino_DataBus *bus = new Arduino_ESP32QSPI(
    LCD_CS, LCD_SCLK, LCD_SDIO0, LCD_SDIO1, LCD_SDIO2, LCD_SDIO3);
Arduino_GFX *gfx = new Arduino_CO5300(
    bus, LCD_RESET, 0 /* rotacion */, false /* ips */, LCD_WIDTH, LCD_HEIGHT,
    22 /* desfase de columna */, 0, 0, 0);

const int BTN_W = 300;
const int BTN_H = 130;
const int BTN_X = (LCD_WIDTH - BTN_W) / 2;
const int BTN_ON_Y  = 90;
const int BTN_OFF_Y = 250;

uint32_t contadorEnvio = 0;
volatile bool hayNuevaRespuesta = false;
volatile int8_t resultadoEnvio = -1;  // -1 sin novedad, 0 fallo, 1 OK
RespuestaOruga ultimaRespuesta;

String estadoEnvio = "Listo";
String estadoRx    = "---";

void onDataSent(const uint8_t *mac, esp_now_send_status_t status) {
  resultadoEnvio = (status == ESP_NOW_SEND_SUCCESS) ? 1 : 0;
}

void onDataRecv(const uint8_t *mac, const uint8_t *data, int len) {
  if (len != sizeof(RespuestaOruga)) return;
  memcpy((void *)&ultimaRespuesta, data, sizeof(RespuestaOruga));
  hayNuevaRespuesta = true;
}

// Texto centrado con la fuente basica (6x8 px por caracter y escala)
void textoCentrado(const String &texto, int y, uint8_t escala,
                   uint16_t color, uint16_t fondo) {
  gfx->setTextSize(escala);
  gfx->setTextColor(color, fondo);
  int ancho = texto.length() * 6 * escala;
  gfx->setCursor((LCD_WIDTH - ancho) / 2, y - 4 * escala);
  gfx->print(texto);
}

void dibujarBoton(int y, const char *texto, uint16_t color) {
  gfx->fillRoundRect(BTN_X, y, BTN_W, BTN_H, 20, color);
  gfx->drawRoundRect(BTN_X, y, BTN_W, BTN_H, 20, BLANCO);
  textoCentrado(texto, y + BTN_H / 2, 6, BLANCO, color);
}

void dibujarEstadoEnvio() {
  gfx->fillRect(0, 405, LCD_WIDTH, 30, NEGRO);
  textoCentrado("TX: " + estadoEnvio, 420, 2, CIAN, NEGRO);
}

void dibujarEstadoRx() {
  gfx->fillRect(0, 440, LCD_WIDTH, 30, NEGRO);
  textoCentrado("RX: " + estadoRx, 455, 2, VERDELIMA, NEGRO);
}

void dibujarInterfaz() {
  gfx->fillScreen(NEGRO);
  textoCentrado("watchorugabasz", 45, 3, NARANJA, NEGRO);
  dibujarBoton(BTN_ON_Y,  "ON",  VERDE);
  dibujarBoton(BTN_OFF_Y, "OFF", ROJO);
  dibujarEstadoEnvio();
  dibujarEstadoRx();
}

void iniciarTactil() {
  pinMode(TP_RESET, OUTPUT);
  digitalWrite(TP_RESET, LOW);
  delay(20);
  digitalWrite(TP_RESET, HIGH);
  delay(100);
  Wire.begin(IIC_SDA, IIC_SCL);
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

void enviarComando(uint8_t cmd) {
  contadorEnvio++;

  MensajeOruga msg;
  msg.comando = cmd;
  msg.contador = contadorEnvio;

  esp_err_t r = esp_now_send(xiaoMac, (uint8_t *)&msg, sizeof(msg));
  if (r == ESP_OK) {
    estadoEnvio = (cmd == CMD_LED_ON) ? "ON #" : "OFF #";
    estadoEnvio += String(contadorEnvio);
  } else {
    estadoEnvio = "Error TX";
  }
  dibujarEstadoEnvio();
}

void procesarRespuesta() {
  if (resultadoEnvio >= 0) {
    estadoEnvio = resultadoEnvio ? "TX OK" : "TX FALLO";
    resultadoEnvio = -1;
    dibujarEstadoEnvio();
  }

  if (!hayNuevaRespuesta) return;
  hayNuevaRespuesta = false;

  RespuestaOruga r;
  noInterrupts();
  memcpy(&r, (const void *)&ultimaRespuesta, sizeof(RespuestaOruga));
  interrupts();

  String ok = (r.ack == ACK_OK) ? "OK" : "ERR";
  String led = r.estadoLed ? "ON" : "OFF";
  estadoRx = "ACK " + ok + " LED=" + led + " #" + String((unsigned long)r.contadorEco);
  dibujarEstadoRx();

  Serial.printf("RX ACK ack=%u cmd=%u led=%u #%lu\n",
                r.ack, r.comandoEco, r.estadoLed,
                (unsigned long)r.contadorEco);
}

void setup() {
  Serial.begin(115200);
  delay(200);

  if (!gfx->begin()) Serial.println("Error iniciando la pantalla");
  iniciarTactil();
  dibujarInterfaz();

  WiFi.mode(WIFI_STA);
  WiFi.disconnect();

  Serial.println();
  Serial.println("=== Amoleds3orugabasz (ESP32-S3 AMOLED 2.06) ===");
  Serial.print("MAC del reloj: ");
  Serial.println(WiFi.macAddress());

  if (esp_now_init() != ESP_OK) {
    Serial.println("Error iniciando ESP-NOW");
    estadoEnvio = "ESP-NOW err";
    dibujarEstadoEnvio();
    while (true) delay(1000);
  }

  esp_now_register_send_cb(onDataSent);
  esp_now_register_recv_cb(onDataRecv);

  esp_now_peer_info_t peer = {};
  memcpy(peer.peer_addr, xiaoMac, 6);
  peer.channel = 0;
  peer.encrypt = false;

  if (esp_now_add_peer(&peer) != ESP_OK) {
    Serial.println("Error anadiendo peer XIAO");
    estadoEnvio = "Peer err";
    dibujarEstadoEnvio();
  } else {
    Serial.println("Peer XIAO anadido");
  }
}

void loop() {
  static bool tocando = false;
  int16_t x, y;
  bool hayDedo = leerTactil(x, y);

  // Solo actua al apoyar el dedo, no mientras se mantiene
  if (hayDedo && !tocando && x >= BTN_X && x <= BTN_X + BTN_W) {
    if (y >= BTN_ON_Y && y <= BTN_ON_Y + BTN_H) {
      enviarComando(CMD_LED_ON);
    } else if (y >= BTN_OFF_Y && y <= BTN_OFF_Y + BTN_H) {
      enviarComando(CMD_LED_OFF);
    }
  }
  tocando = hayDedo;

  procesarRespuesta();
  delay(20);
}
