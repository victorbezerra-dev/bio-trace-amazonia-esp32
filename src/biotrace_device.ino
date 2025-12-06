#include <WiFi.h>
#include <HTTPClient.h>
#include <Preferences.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <DHT.h>
#include <ArduinoJson.h>

#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 64
#define OLED_RESET -1
Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, OLED_RESET);

#define DHTPIN 4
#define DHTTYPE DHT11
DHT dht(DHTPIN, DHTTYPE);

const int botao1 = 13;
const int botao2 = 26;

const int led1 = 14;
const int led2 = 23;
const int led3 = 27;
const int led4 = 25;

Preferences prefs;

String batchId = "";
unsigned long lastSend = 0;
const unsigned long sendInterval = 60000;

const char* ssid = "<<SSID>>";
const char* password = "<<PASSWORD>>";

String API_BASE = "<<API_URL>>";

void centralizarTexto(String texto, int y) {
  int16_t x1, y1;
  uint16_t w, h;
  display.getTextBounds(texto, 0, y, &x1, &y1, &w, &h);
  int x = (SCREEN_WIDTH - w) / 2;
  display.setCursor(x, y);
  display.print(texto);
}

void showStatus(String l1, String l2 = "") {
  display.clearDisplay();
  display.setTextSize(2);
  centralizarTexto(l1, 10);
  if (l2.length() > 0) centralizarTexto(l2, 35);
  display.display();
}

void loadBatch() {
  batchId = prefs.getString("batch", "");
}

void saveBatch(String id) {
  batchId = id;
  prefs.putString("batch", id);
}

void resetBatch() {
  prefs.putString("batch", "");
  batchId = "";
}

void updateLEDs() {
  digitalWrite(led1, WiFi.isConnected());
  digitalWrite(led2, batchId != "");
  digitalWrite(led3, batchId == "");
}

void showBatch() {
  display.clearDisplay();

  display.setTextSize(2);
  centralizarTexto("Lote", 0);

  display.setTextSize(2);

  int meio = batchId.length() / 2;
  String p1 = batchId.substring(0, meio);
  String p2 = batchId.substring(meio);

  centralizarTexto(p1, 25);
  centralizarTexto(p2, 45);

  display.display();
}


void sendIoTUpdate() {
  float t = dht.readTemperature();
  float h = dht.readHumidity();

  if (isnan(t) || isnan(h)) {
    showStatus("ERRO DHT", "");
    return;
  }

  digitalWrite(led4, HIGH);

  HTTPClient http;
  http.setTimeout(60000);
  http.begin(API_BASE + "/events/iot");
  http.addHeader("Content-Type", "application/json");

  StaticJsonDocument<256> body;
  body["batchId"] = batchId;
  body["temperature"] = t;
  body["humidity"] = h;

  String json;
  serializeJson(body, json);

  http.POST(json);
  http.end();

  String l2 = "T=" + String(t, 1) + " H=" + String(h, 0);
  showStatus("Enviado", l2);

  delay(5000);
  showBatch();

  digitalWrite(led4, LOW);
}

void setup() {
  Serial.begin(115200);
  dht.begin();

  Wire.begin(32, 33);

  if (!display.begin(SSD1306_SWITCHCAPVCC, 0x3C)) {
    while (true) {}
  }

  display.clearDisplay();
  display.setTextColor(SSD1306_WHITE);
  display.setRotation(2);

  pinMode(led1, OUTPUT);
  pinMode(led2, OUTPUT);
  pinMode(led3, OUTPUT);
  pinMode(led4, OUTPUT);

  pinMode(botao1, INPUT_PULLUP);
  pinMode(botao2, INPUT_PULLUP);

  prefs.begin("biotrace", false);
  loadBatch();

  showStatus("Conectando", "WiFi");
  WiFi.begin(ssid, password);
  while (WiFi.status() != WL_CONNECTED) {
    delay(300);
  }

  IPAddress ip = WiFi.localIP();
  showStatus("WiFi OK", ip.toString());

  if (batchId != "") showBatch();
}

void loop() {
  updateLEDs();

  if (digitalRead(botao1) == LOW) {
    showStatus("Criando", "lote");

    HTTPClient http;
    http.setTimeout(60000);
    http.begin(API_BASE + "/batches/create");
    http.addHeader("Content-Type", "application/json");

    int code = http.POST("{}");
    if (code > 0) {
      String resp = http.getString();
      StaticJsonDocument<256> json;
      DeserializationError err = deserializeJson(json, resp);
      if (!err && json.containsKey("batchId")) {
        saveBatch(json["batchId"].as<String>());
        showBatch();
      } else {
        showStatus("Erro", "resposta");
      }
    } else {
      showStatus("Erro HTTP", String(code));
    }

    http.end();
    delay(800);
  }

  if (digitalRead(botao2) == LOW) {
    resetBatch();
    showStatus("Lote", "resetado");
    delay(800);
  }

  if (batchId != "" && millis() - lastSend > sendInterval) {
    lastSend = millis();
    sendIoTUpdate();
  }
}
