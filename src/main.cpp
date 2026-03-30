//*********************************************************************************************
// PROJECT: D1 Mini / Lolin NodeMCU Zolder Sensornode v3.1
// AUTEUR: Gemini / Gebruiker
// DATUM: 21-03-2026
// 
// BESCHRIJVING:
// Deze node meet Temperatuur, Luchtvochtigheid en Luchtdruk via een BME280 sensor.
// De data wordt geformatteerd als JSON en via MQTT verzonden naar een centrale broker.
// Inclusief Arduino OTA (Over-The-Air) voor updates zonder USB-kabel.
//
// HARDWARE CONFIGURATIE:
// - Module: Lolin NodeMCU v1 (ESP8266)
// - Sensor: BME280 (I2C interface)
// - Pin D1 (GPIO5) -> SCL
// - Pin D2 (GPIO4) -> SDA
// - Voeding: 3.3V vanuit NodeMCU
//
// LOGICA EN CORRECTIES:
// 1. STABIELE DRUK: Gebruikt SAMPLING_X16 en FILTER_X16 om de '728 hPa' dip te voorkomen.
// 2. JSON: Verstuurt labels BME_TEMP, BME_HUM, BME_PRESS voor Node-RED verwerking.
// 3. MQTT: Verbindt met 192.168.1.16 en luistert op topic 'D1Mini/LIVE' voor statuschecks.
// 4. OTA: Updatebaar via netwerk onder hostname 'D1Mini-Zolder'.
// 5. CODE OPTIMALISATIES: geen dynamic String in callback, `const char*` topics, unieke MQTT clientID,
//    reconnect logging, BME280 failsafe restart, standaard VLA payload string met snprintf.
//*********************************************************************************************

#include <Arduino.h>
#include <ESP8266WiFi.h>
#include <PubSubClient.h>
#include <ESP8266mDNS.h>
#include <WiFiUdp.h>
#include <ArduinoOTA.h>
#include <Wire.h>
#include <Adafruit_Sensor.h>
#include <Adafruit_BME280.h>
#include "secrets.h"

// --- NETWERKINSTELLINGEN ---
const char* ssid = SECRET_SSID;
const char* password = SECRET_PASS;
const char* mqtt_server = SECRET_MQTT;

// --- MQTT TOPICS ---
const char* topic_input  = "D1Mini/LIVE"; // Voor inkomende commando's zoals "Live?"
const char* topic_output = "D1Mini/TEXT"; // Waar de sensordata naartoe wordt gestuurd

// --- OBJECTEN ---
Adafruit_BME280 bme; 
WiFiClient espClient;
PubSubClient client(espClient);

char mqttClientId[24];
unsigned long lastMsg = 0;
const long interval = 10000; // Meetinterval: elke 10 seconden
unsigned long lastWifiTry = 0;
unsigned long lastMqttTry = 0;

// --- FUNCTIE: MQTT CALLBACK ---
// Deze functie reageert als de broker een bericht stuurt naar 'D1Mini/LIVE'
void callback(char* topic, byte* payload, unsigned int length) {
  // Vermijd String-opbouw op ESP8266 om heap-fragmentatie te minimaliseren
  if (length == 5 && memcmp(payload, "Live?", 5) == 0) {
    client.publish(topic_output, "LIVE OK - BME280 Zolder");
    Serial.println("MQTT command received: Live?");
  }
}

// --- FUNCTIE: WIFI SETUP ---
void setup_wifi() {
  delay(10);
  WiFi.mode(WIFI_STA); // Zet ESP in Station-modus (client)
  WiFi.begin(ssid, password);
  Serial.printf("Verbind met WiFi %s...\n", ssid);
}

// --- FUNCTIE: OTA SETUP ---
void setup_ota() {
  ArduinoOTA.setHostname("D1Mini-Zolder");
  ArduinoOTA.begin();
}

// --- FUNCTIE: MQTT RECONNECT ---
// Zorgt voor een eenmalige poging tot verbinding met de broker (zonder te blokkeren)
void reconnect() {
  // Probeer de MQTT-verbinding op te bouwen met unieke client-ID
#if defined(SECRET_MQTT_USER) && defined(SECRET_MQTT_PASS)
  bool connected = client.connect(mqttClientId, SECRET_MQTT_USER, SECRET_MQTT_PASS);
#else
  bool connected = client.connect(mqttClientId);
#endif

  if (connected) {
    Serial.println("MQTT connected");
    client.subscribe(topic_input); // Luister weer naar Live? commando's
    client.publish(topic_output, "D1Mini BME280 System Online");
  } else {
    int state = client.state();
    Serial.printf("MQTT connect failed, state %d\n", state);
  }
}

void setup() {
  Serial.begin(115200);
  delay(100);
  Serial.println("Startup D1Mini-Zolder");

  snprintf(mqttClientId, sizeof(mqttClientId), "D1Mini-%X", (unsigned int)ESP.getChipId());

  Wire.begin(D2, D1); // SDA = D2, SCL = D1

  setup_wifi();
  setup_ota();
  
  client.setServer(mqtt_server, 1883);
  client.setCallback(callback);

  // Initialiseer de sensor op I2C adres 0x76
  if (!bme.begin(0x76)) {
    Serial.println("Fout: BME280 niet gevonden, herstart in 5s");
    delay(5000);
    ESP.restart();
  }

  // --- CONFIGURATIE BME280 VOOR ACCURAATHEID ---
  // We gebruiken MODE_NORMAL zodat de sensor constant meet op de achtergrond.
  // Door SAMPLING_X16 op de druk te zetten en een intern FILTER_X16 toe te voegen,
  // vangen we uitschieters (zoals de 728 hPa fout) hardwarematig op.
  bme.setSampling(Adafruit_BME280::MODE_NORMAL,
                  Adafruit_BME280::SAMPLING_X2,  // Temperatuur
                  Adafruit_BME280::SAMPLING_X16, // Luchtdruk (Max sampling)
                  Adafruit_BME280::SAMPLING_X1,  // Vochtigheid
                  Adafruit_BME280::FILTER_X16,   // Intern IIR Filter
                  Adafruit_BME280::STANDBY_MS_500);
}

void loop() {
  ArduinoOTA.handle(); // Controleer op nieuwe firmware updates over WiFi
  
  unsigned long now = millis();

  // 1. Controleer of WiFi nog verbonden is
  if (WiFi.status() != WL_CONNECTED) {
    if (client.connected()) {
      client.disconnect();
    }
    if (now - lastWifiTry > 5000) {
      lastWifiTry = now;
      Serial.println("WiFi verbinding weg, probeer opnieuw...");
      WiFi.begin(ssid, password); // Probeer opnieuw te verbinden
    }
    return; // Wacht met de rest van de loop totdat WiFi weer beschikbaar is
  }

  // 2. Controleer of MQTT nog verbonden is
  if (!client.connected()) {
    if (now - lastMqttTry > 5000) {
      lastMqttTry = now;
      reconnect();
    }
    return; // Wacht met de rest van de loop totdat MQTT weer verbonden is
  }
  
  client.loop(); // Verwerk MQTT verkeer

  if (now - lastMsg > interval) {
    lastMsg = now;

    // 1. Data uitlezen en omrekenen
    // bme.readPressure() geeft Pascal, delen door 100.0F geeft hPa (millibar)
    float temp = roundf(bme.readTemperature() * 100) / 100;
    float hum  = roundf(bme.readHumidity() * 100) / 100;
    float pres = roundf((bme.readPressure() / 100.0F) * 100) / 100;

    // 2. JSON als string (direct zonder ArduinoJson) en verzenden
    char payload[128];
    int len = snprintf(payload, sizeof(payload), "{\"BME_TEMP\":%.2f,\"BME_HUM\":%.2f,\"BME_PRESS\":%.2f}", temp, hum, pres);
    if (len > 0 && len < (int)sizeof(payload)) {
      client.publish(topic_output, payload);
      Serial.printf("Publish: %s\n", payload);
    } else {
      Serial.println("Fout: payload werd te lang of kon niet geformatteerd worden");
    }
  }
}