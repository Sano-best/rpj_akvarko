/*
  AquaControl – ESP32 posiela teplotu vody do appky AquaControl (verzia 8).

  Zapojenie (balík 1: teplota):
    DS18B20 (vodotesná sonda)  ->  ESP32
      červený  (VCC)            ->  3V3
      čierny   (GND)            ->  GND
      žltý     (DATA)           ->  GPIO 4  + rezistor 4,7 kΩ medzi DATA a 3V3

  Knižnice (Arduino IDE -> Správca knižníc):
    - OneWire           (Paul Stoffregen)
    - DallasTemperature (Miles Burton)
  Doska: "ESP32 Dev Module" (balík dosiek esp32 od Espressif).

  Postup:
    1. V appke: Nastavenia -> Senzory ESP32 -> zaškrtni „Prijímať dáta z ESP32“ -> Uložiť.
       Appka ukáže adresu (napr. http://192.168.1.23:8080/ingest) a token.
    2. Adresu a token prepíš nižšie, doplň Wi-Fi a nahraj program do ESP32.
    3. V Serial Monitore (115200) uvidíš odpoveď appky, na Domov sa objaví dlaždica „Teplota“.

  Appka ukladá hodnoty po úsekoch (tolerancia sa nastavuje v appke), preto môže ESP32 posielať často –
  databáza nenarastá, kým sa teplota nemení.
*/

#include <WiFi.h>
#include <HTTPClient.h>
#include <OneWire.h>
#include <DallasTemperature.h>

// ----- NASTAV -----
const char* WIFI_SSID   = "NAZOV_WIFI";
const char* WIFI_PASS   = "HESLO_WIFI";
const char* SERVER_URL  = "http://192.168.1.23:8080/ingest";  // adresa z Nastavení v appke
const char* TOKEN       = "SKOPIRUJ_Z_APPKY";                 // token z Nastavení v appke
const int   AQUARIUM_ID = 1;          // číslo akvária (Nastavenia -> Akváriá, prvé má 1)
const unsigned long SEND_EVERY_MS = 60UL * 1000;  // ako často posielať (60 s)
const int   ONE_WIRE_PIN = 4;         // GPIO, na ktorom je DATA sondy DS18B20
const int   SAMPLES = 5;              // z koľkých meraní sa spraví priemer (menej šumu)

OneWire oneWire(ONE_WIRE_PIN);
DallasTemperature sensors(&oneWire);
unsigned long lastSend = 0;

void connectWiFi() {
  if (WiFi.status() == WL_CONNECTED) return;
  Serial.printf("Pripájam sa na Wi-Fi %s", WIFI_SSID);
  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASS);
  unsigned long start = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - start < 20000) {
    delay(500);
    Serial.print(".");
  }
  if (WiFi.status() == WL_CONNECTED) {
    Serial.printf("\nPripojené, IP ESP32: %s\n", WiFi.localIP().toString().c_str());
  } else {
    Serial.println("\nWi-Fi sa nepripojila, skúsim pri ďalšom meraní.");
  }
}

// Priemer z niekoľkých meraní; NAN, ak sonda nie je pripojená.
float readTemperature() {
  float sum = 0;
  int ok = 0;
  for (int i = 0; i < SAMPLES; i++) {
    sensors.requestTemperatures();
    float t = sensors.getTempCByIndex(0);
    if (t != DEVICE_DISCONNECTED_C && t > -20 && t < 60) {
      sum += t;
      ok++;
    }
    delay(200);
  }
  return ok ? sum / ok : NAN;
}

bool sendToApp(float temp) {
  connectWiFi();
  if (WiFi.status() != WL_CONNECTED) return false;

  // JSON pre appku. Ďalšie senzory (balík 2) pridaj ako ďalšie polia, napr. ",\"no2\":0.1" alebo ",\"kh\":6".
  // Appka pozná kľúče: temp, no2, no3, gh, kh, ph, cl2.
  String body = String("{\"token\":\"") + TOKEN + "\",\"aquarium\":" + AQUARIUM_ID +
                ",\"temp\":" + String(temp, 2) + "}";

  HTTPClient http;
  http.begin(SERVER_URL);
  http.addHeader("Content-Type", "application/json");
  http.setTimeout(5000);
  int code = http.POST(body);
  String answer = code > 0 ? http.getString() : http.errorToString(code);
  http.end();

  Serial.printf("Odoslané %s -> %d %s\n", body.c_str(), code, answer.c_str());
  if (code == 403) Serial.println("Zlý token – skopíruj ho z Nastavení v appke.");
  return code == 200;
}

void setup() {
  Serial.begin(115200);
  delay(300);
  sensors.begin();
  Serial.printf("Nájdené sondy DS18B20: %d\n", sensors.getDeviceCount());
  connectWiFi();
  lastSend = millis() - SEND_EVERY_MS;  // prvé meranie hneď po štarte
}

void loop() {
  if (millis() - lastSend >= SEND_EVERY_MS) {
    lastSend = millis();
    float temp = readTemperature();
    if (isnan(temp)) {
      Serial.println("Sonda DS18B20 neodpovedá – skontroluj zapojenie a rezistor 4,7 kΩ.");
    } else {
      sendToApp(temp);
    }
  }
  delay(50);
}
