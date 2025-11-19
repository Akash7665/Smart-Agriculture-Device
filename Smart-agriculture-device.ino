// ===========================================================
// SMART SOIL MONITORING SYSTEM (ESP32) – FINAL UPDATED VERSION
// Shows both TDS and EC on LCD and uses BOTH to calculate NPK
// ===========================================================

#include <WiFi.h>
#include <HTTPClient.h>
#include <OneWire.h>
#include <DallasTemperature.h>
#include <LiquidCrystal_I2C.h>

// ---------- Wi-Fi & ThingSpeak ----------
const char* ssid = "Realme11";
const char* password = "1234567890";
String apiKey = "J1RY581H99P1MA3S";
const int channelID = 3153946;

// ---------- LCD ----------
LiquidCrystal_I2C lcd(0x3F, 16, 2);

// ---------- DS18B20 ----------
#define ONE_WIRE_BUS 15
OneWire oneWire(ONE_WIRE_BUS);
DallasTemperature tempSensor(&oneWire);

// ---------- Analog Pins ----------
#define PH_PIN 34
#define MOISTURE_PIN 35
#define TDS_PIN 32

// ---------- Calibration ----------
float tempOffset = +2.0;

int AirValue = 3150;
int WaterValue = 1200;

float phNeutralVoltage = 1.10;
float phSlope = 3.0;

float tdsCalibrationFactor = 0.5;

// ---------- Variables ----------
float temperatureC, phValue, moisturePercent, tdsValue, ecValue;
int nitrogen, phosphorus, potassium;

// ===========================================================
// SETUP
// ===========================================================
void setup() {
  Serial.begin(115200);

  lcd.init();
  lcd.backlight();
  lcd.print("Smart Soil System");
  delay(2000);
  lcd.clear();

  tempSensor.begin();

  // WiFi
  WiFi.begin(ssid, password);
  lcd.print("Connecting WiFi");
  while (WiFi.status() != WL_CONNECTED) {
    delay(300);
    Serial.print(".");
  }
  lcd.clear();
  lcd.print("WiFi Connected");
  delay(1000);
  lcd.clear();
}

// ===========================================================
// MAIN LOOP
// ===========================================================
void loop() {

  // ---- WiFi Auto Reconnect ----
  if (WiFi.status() != WL_CONNECTED) {
    WiFi.disconnect();
    WiFi.begin(ssid, password);
    Serial.println("Reconnecting WiFi...");
    delay(1000);
  }

  // ================= TEMPERATURE =================
  tempSensor.requestTemperatures();
  float rawTemp = tempSensor.getTempCByIndex(0);
  float calibratedTemp = rawTemp + tempOffset;

  // ================= MOISTURE =================
  int moistRaw = analogRead(MOISTURE_PIN);
  moisturePercent = map(moistRaw, AirValue, WaterValue, 0, 100);
  moisturePercent = constrain(moisturePercent, 0, 100);

  // ================= pH =================
  int phRaw = analogRead(PH_PIN);
  float phVoltage = (phRaw / 4095.0) * 3.3;
  phValue = 7.0 + ((phNeutralVoltage - phVoltage) * phSlope);
  phValue = constrain(phValue, 0, 14);

  // ================= TDS + EC =================
  int tdsRaw = analogRead(TDS_PIN);
  float tdsVoltage = (tdsRaw / 4095.0) * 3.3;

  tdsValue = (133.42 * pow(tdsVoltage, 3)
               - 255.86 * pow(tdsVoltage, 2)
               + 857.39 * tdsVoltage);

  tdsValue *= tdsCalibrationFactor;  // apply calibration

  ecValue = tdsValue / 640.0;  // EC in mS/cm

  // ===================================================
  // NEW: ADVANCED NPK SYNTHETIC MODEL (TDS + EC BASED)
  // ===================================================

  float soil_strength = (ecValue * 0.7) + ((tdsValue / 2000.0) * 0.3);

  if (soil_strength <= 0.01) {
    nitrogen = 0;
    phosphorus = 0;
    potassium = 0;
  }
  else if (soil_strength < 0.2) {
    nitrogen = 10; phosphorus = 5; potassium = 15;
  }
  else if (soil_strength < 0.5) {
    nitrogen = 25; phosphorus = 12; potassium = 35;
  }
  else if (soil_strength < 1.0) {
    nitrogen = 50; phosphorus = 28; potassium = 70;
  }
  else if (soil_strength < 2.0) {
    nitrogen = 90; phosphorus = 55; potassium = 110;
  }
  else {
    nitrogen = 140; phosphorus = 90; potassium = 160;
  }

  // ================= LCD SCREEN 1 =================
  lcd.clear();
  lcd.setCursor(0, 0);
  lcd.print("T:");
  lcd.print(calibratedTemp, 1);
  lcd.print(" pH:");
  lcd.print(phValue, 1);

  lcd.setCursor(0, 1);
  lcd.print("M:");
  lcd.print(moisturePercent);
  lcd.print("% TDS:");
  lcd.print(tdsValue, 0);

  delay(2500);

  // ================= LCD SCREEN 2 =================
  lcd.clear();
  lcd.setCursor(0, 0);
  lcd.print("EC:");
  lcd.print(ecValue, 2);
  lcd.print("ms");

  lcd.setCursor(0, 1);
  lcd.print("N:");
  lcd.print(nitrogen);
  lcd.print(" P:");
  lcd.print(phosphorus);
  lcd.print(" K:");
  lcd.print(potassium);

  delay(2500);

  // ================= THINGSPEAK POST UPLOAD =================
  static unsigned long lastUpload = 0;

  if (WiFi.status() == WL_CONNECTED && millis() - lastUpload > 12000) {

    HTTPClient http;

    String url = "http://api.thingspeak.com/update?api_key=" + apiKey;
    http.begin(url);
    http.addHeader("Content-Type", "application/x-www-form-urlencoded");

    String postData =
      "field1=" + String(nitrogen) +
      "&field2=" + String(phosphorus) +
      "&field3=" + String(potassium) +
      "&field4=" + String(phValue, 2) +
      "&field5=" + String(calibratedTemp, 1) +
      "&field6=" + String(moisturePercent, 0) +
      "&field7=" + String(tdsValue, 0) +
      "&field8=" + String(ecValue, 3);

    int code = http.POST(postData);
    http.end();

    Serial.print("ThingSpeak Response: ");
    Serial.println(code);

    lastUpload = millis();
  }

  delay(200);
}
