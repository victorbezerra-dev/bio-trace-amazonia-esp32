#include <WiFi.h>
#include <HTTPClient.h>
#include <Preferences.h>
#include <LiquidCrystal_I2C.h>
#include <DHT.h>
#include <ArduinoJson.h>

#define DHTPIN 4
#define DHTTYPE DHT11

#define BTN_START 12
#define BTN_RESET 14

#define LED_WIFI 2
#define LED_BATCH 15
#define LED_ERROR 5
#define LED_SEND 18

DHT dht(DHTPIN, DHTTYPE);
LiquidCrystal_I2C lcd(0x27, 16, 2);
Preferences prefs;

String batchId = "";
unsigned long lastSend = 0;
const unsigned long sendInterval = 10000;

const char* ssid = "SEU_WIFI";
const char* password = "SUA_SENHA";

String API_BASE = "<<BASE_URL>>";

void lcdStatus(String l1, String l2 = "") {
  lcd.clear();
  lcd.setCursor(0, 0);
  lcd.print(l1);
  lcd.setCursor(0, 1);
  lcd.print(l2);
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
  digitalWrite(LED_WIFI, WiFi.isConnected());
  digitalWrite(LED_BATCH, batchId != "");
  digitalWrite(LED_ERROR, batchId == "");
}

void sendIoTUpdate() {
  float t = dht.readTemperature();
  float h = dht.readHumidity();
  if (isnan(t) || isnan(h)) {
    lcdStatus("Erro no DHT!");
    return;
  }

  digitalWrite(LED_SEND, HIGH);

  HTTPClient http;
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

  lcdStatus("Enviado:", "T=" + String(t) + " H=" + String(h));

  delay(300);
  digitalWrite(LED_SEND, LOW);
}

void setup() {
  Serial.begin(115200);

  pinMode(BTN_START, INPUT_PULLUP);
  pinMode(BTN_RESET, INPUT_PULLUP);
  pinMode(LED_WIFI, OUTPUT);
  pinMode(LED_BATCH, OUTPUT);
  pinMode(LED_ERROR, OUTPUT);
  pinMode(LED_SEND, OUTPUT);

  lcd.init();
  lcd.backlight();
  lcdStatus("Iniciando...");

  prefs.begin("biotrace", false);
  loadBatch();

  lcdStatus("Conectando WiFi");
  WiFi.begin(ssid, password);
  while (WiFi.status() != WL_CONNECTED) {
    delay(300);
    digitalWrite(LED_WIFI, !digitalRead(LED_WIFI));
  }

  digitalWrite(LED_WIFI, HIGH);
  lcdStatus("WiFi conectado", WiFi.localIP().toString());

  dht.begin();
}

void loop() {
  updateLEDs();

  if (digitalRead(BTN_START) == LOW) {
    lcdStatus("Criando lote...");
    HTTPClient http;
    http.begin(API_BASE + "/batches/create");
    http.addHeader("Content-Type", "application/json");

    int code = http.POST("{}");
    if (code > 0) {
      String resp = http.getString();
      StaticJsonDocument<256> json;
      deserializeJson(json, resp);
      saveBatch(json["batchId"].as<String>());
      lcdStatus("Lote vinculado", batchId);
    }

    http.end();
    delay(800);
  }

  if (digitalRead(BTN_RESET) == LOW) {
    resetBatch();
    lcdStatus("Lote resetado");
    delay(800);
  }

  if (batchId != "" && millis() - lastSend > sendInterval) {
    lastSend = millis();
    sendIoTUpdate();
  }
}
