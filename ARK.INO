#define BLYNK_TEMPLATE_ID "TMPL3jH67xcz8"
#define BLYNK_TEMPLATE_NAME "flood guard "
#define BLYNK_AUTH_TOKEN "wSykTKlQrf5gGo4qZKFD1L1ZeHmLQKZb"

#define BLYNK_PRINT Serial
#include <WiFi.h>
#include <WiFiClient.h>
#include <BlynkSimpleEsp32.h>
#include <ThingESP.h>
#include <DHT.h>

// ---------- WiFi ----------
char ssid[] = "Arduino";
char pass[] = "123456789";

// ---------- Pins ----------
#define DHTPIN 4
#define DHTTYPE DHT22
#define RAIN_ANALOG 34
#define SOIL_ANALOG 35
#define TRIG 27
#define ECHO 26
#define LIGHT 23
#define BUZZER 22
#define LED_GREEN 19
#define LED_YELLOW 18
#define LED_ORANGE 5
#define LED_RED 17

// ---------- Global Variables ----------
float temperature = 0, humidity = 0;
float soilMoisture = 0, rainValue = 0, floodLevel = 0;
int rainChance = 0, floodRisk = 0, landslideRisk = 0;
int floodIncreaseChance = 0;
bool buzzerState = false;

// ---------- Smoothing buffers ----------
#define SMOOTH_SIZE 10
float tempBuffer[SMOOTH_SIZE] = {0};
float humBuffer[SMOOTH_SIZE] = {0};
float rainBuffer[SMOOTH_SIZE] = {0};
float soilBuffer[SMOOTH_SIZE] = {0};
float floodBuffer[SMOOTH_SIZE] = {0};
int bufferIndex = 0;

// ---------- Alert Flags ----------
bool floodAlertSent = false;
bool landslideAlertSent = false;
bool rainAlertSent = false;

// ---------- Objects ----------
DHT dht(DHTPIN, DHTTYPE);
BlynkTimer timer;
ThingESP32 thing("goldenvicuna", "ARKNET", "Admin@ARK");

// ---------- Helper: Moving Average ----------
float smoothValue(float *buffer, float newValue) {
  buffer[bufferIndex] = newValue;
  float sum = 0;
  for (int i = 0; i < SMOOTH_SIZE; i++) sum += buffer[i];
  return sum / SMOOTH_SIZE;
}

// ---------- Sensor Reading ----------
void readSensors() {
  float t = dht.readTemperature();
  float h = dht.readHumidity();
  if (!isnan(t)) temperature = smoothValue(tempBuffer, t);
  if (!isnan(h)) humidity = smoothValue(humBuffer, h);

  rainValue = analogRead(RAIN_ANALOG);
  rainChance = constrain(map(smoothValue(rainBuffer, rainValue), 4095, 0, 0, 100), 0, 100);

  soilMoisture = analogRead(SOIL_ANALOG);
  int soilPercent = map(smoothValue(soilBuffer, soilMoisture), 4095, 0, 0, 100);

  // HC-SR04 Flood level
  digitalWrite(TRIG, LOW); delayMicroseconds(2);
  digitalWrite(TRIG, HIGH); delayMicroseconds(10);
  digitalWrite(TRIG, LOW);
  long duration = pulseIn(ECHO, HIGH, 30000);
  floodLevel = (duration * 0.0343) / 2;
  floodLevel = smoothValue(floodBuffer, floodLevel);
  if (floodLevel < 0 || floodLevel > 100) floodLevel = 0;

  // ---- Weighted Analysis ----
  floodRisk = constrain(map(floodLevel, 0, 25, 0, 100), 0, 100);
  floodIncreaseChance = constrain((rainChance * 0.6) + (floodRisk * 0.4), 0, 100);
  landslideRisk = constrain((rainChance + (100 - soilPercent)) / 2, 0, 100);

  bufferIndex = (bufferIndex + 1) % SMOOTH_SIZE;
}

// ---------- Update Warnings ----------
void updateWarnings() {
  digitalWrite(LED_GREEN, LOW);
  digitalWrite(LED_YELLOW, LOW);
  digitalWrite(LED_ORANGE, LOW);
  digitalWrite(LED_RED, LOW);

  if (floodRisk < 25 && rainChance < 30) digitalWrite(LED_GREEN, HIGH);
  else if (floodRisk < 50) digitalWrite(LED_YELLOW, HIGH);
  else if (floodRisk < 75) digitalWrite(LED_ORANGE, HIGH);
  else digitalWrite(LED_RED, HIGH);

  if (floodRisk > 80 || landslideRisk > 80 || rainChance > 80) {
    buzzerState = true;
    digitalWrite(BUZZER, HIGH);
  } else if (!buzzerState) {
    digitalWrite(BUZZER, LOW);
  }
}

// ---------- Send Data to Blynk ----------
void sendToBlynk() {
  Blynk.virtualWrite(V0, temperature);
  Blynk.virtualWrite(V2, humidity);
  Blynk.virtualWrite(V3, rainChance);
  Blynk.virtualWrite(V4, map(soilMoisture, 4095, 0, 0, 100));
  Blynk.virtualWrite(V5, millis() / 1000);
  Blynk.virtualWrite(V6, floodLevel);
  Blynk.virtualWrite(V7, landslideRisk);
  Blynk.virtualWrite(V8, digitalRead(LIGHT));
  Blynk.virtualWrite(V9, buzzerState);
  Blynk.virtualWrite(V10, digitalRead(LED_GREEN));
  Blynk.virtualWrite(V11, digitalRead(LED_YELLOW));
  Blynk.virtualWrite(V12, digitalRead(LED_ORANGE));
  Blynk.virtualWrite(V13, digitalRead(LED_RED));
  Blynk.virtualWrite(V14, floodRisk);
  Blynk.virtualWrite(V15, floodIncreaseChance);
  Blynk.virtualWrite(V16, rainValue);
}

// ---------- Disaster Risk Messages ----------
String getDRMMessage() {
  String drm = "";
  if (floodRisk > 80) drm += " Flood Risk High! Move to safe area. ";
  else if (floodRisk > 50) drm += " Flood Alert! Stay alert near rivers. ";
  if (landslideRisk > 80) drm += " Landslide Risk High! Evacuate if possible. ";
  else if (landslideRisk > 50) drm += " Landslide Risk Moderate! Avoid slopes. ";
  if (rainChance > 80) drm += " Heavy Rain! Stay indoors. ";
  else if (rainChance > 50) drm += " Rain Alert! Carry umbrella. ";
  return drm;
}

// ---------- Before Disaster Guidance ----------
String getBeforeDisasterGuidance() {
  String before = "";
  if (floodRisk > 50) before += " Check drains & clear water paths. ";
  if (floodIncreaseChance > 60) before += " Prepare sandbags & emergency kits. ";
  if (landslideRisk > 50) before += " Avoid unstable slopes & secure loose soil. ";
  if (rainChance > 50) before += " Keep umbrella/raincoat & plan safe travel routes. ";
  return before;
}

// ---------- During Disaster Guidance ----------
String getDuringDisasterGuidance() {
  String during = "";
  if (floodRisk > 70) during += " During Flood: Move to high ground, avoid floodwater. ";
  if (landslideRisk > 70) during += " During Landslide: Evacuate safely & follow emergency plan. ";
  if (rainChance > 70) during += " Stay indoors, avoid roads prone to flooding. ";
  return during;
}

// ---------- After Disaster Guidance ----------
String getAfterDisasterGuidance() {
  String after = "";
  if (floodRisk > 50) after += " After Flood: Check home safety, clean debris, restore water supply. ";
  if (landslideRisk > 50) after += " After Landslide: Assess property, repair damages, support community. ";
  return after;
}

// ---------- ThingESP Command Handler ----------
String HandleResponse(String query) {
  query.toLowerCase();
  if (query == "light on") { digitalWrite(LIGHT, HIGH); return " Light ON"; }
  else if (query == "light off") { digitalWrite(LIGHT, LOW); return " Light OFF"; }
  else if (query == "buzzer on") { buzzerState = true; digitalWrite(BUZZER, HIGH); return " Buzzer ON"; }
  else if (query == "buzzer off") { buzzerState = false; digitalWrite(BUZZER, LOW); return " Buzzer OFF"; }
  else if (query == "status") {
    String statusMsg = "temperature : " + String(temperature,1) + "°C | humidity :  " + String(humidity,1) + "%" +
                       " | rain Chance :  " + String(rainChance) + "%" +
                       " | soil Moisture : " + String(map(soilMoisture,4095,0,0,100)) + "%" +
                       " | flood Level : " + String(floodLevel,1) + "cm (" + String(floodRisk) + "%)" +
                       " | flood Increase Chance : " + String(floodIncreaseChance) + "%" +
                       " | land slide Risk : " + String(landslideRisk) + "%";

    statusMsg += " | DRM: " + getDRMMessage();
    statusMsg += " | Before: " + getBeforeDisasterGuidance();
    statusMsg += " | During: " + getDuringDisasterGuidance();
    statusMsg += " | After: " + getAfterDisasterGuidance();

    return statusMsg;
  }
  return "Invalid Command! Use: light on/off, buzzer on/off, status";
}

// ---------- Virtual Pin Handlers ----------
BLYNK_WRITE(V8) { digitalWrite(LIGHT, param.asInt()); }
BLYNK_WRITE(V9) { buzzerState = param.asInt(); digitalWrite(BUZZER, buzzerState); }

// ---------- Setup ----------
void setup() {
  Serial.begin(115200);
  dht.begin();

  pinMode(LIGHT, OUTPUT);
  pinMode(BUZZER, OUTPUT);
  pinMode(LED_GREEN, OUTPUT);
  pinMode(LED_YELLOW, OUTPUT);
  pinMode(LED_ORANGE, OUTPUT);
  pinMode(LED_RED, OUTPUT);
  pinMode(TRIG, OUTPUT);
  pinMode(ECHO, INPUT);

  thing.SetWiFi(ssid, pass);
  thing.initDevice();
  Blynk.begin(BLYNK_AUTH_TOKEN, ssid, pass);

  timer.setInterval(2000L, []() {
    readSensors();
    updateWarnings();
    sendToBlynk();
  });
}

// ---------- Main Loop ----------
void loop() {
  thing.Handle();
  Blynk.run();
  timer.run();
}
