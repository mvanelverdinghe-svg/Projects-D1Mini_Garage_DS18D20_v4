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
#include <ArduinoJson.h> // Vereist versie 5.13.4 in platformio.ini

// --- NETWERKINSTELLINGEN ---
const char* ssid = "WiFi-2.4-4753";
const char* password = "058899C117";
const char* mqtt_server = "192.168.1.16";

// --- MQTT TOPICS ---
char* topic_input  = "D1Mini/LIVE"; // Voor inkomende commando's zoals "Live?"
char* topic_output = "D1Mini/TEXT"; // Waar de sensordata naartoe wordt gestuurd

// --- OBJECTEN ---
Adafruit_BME280 bme; 
WiFiClient espClient;
PubSubClient client(espClient);

unsigned long lastMsg = 0;
const long interval = 10000; // Meetinterval: elke 10 seconden

// --- FUNCTIE: MQTT CALLBACK ---
// Deze functie reageert als de broker een bericht stuurt naar 'D1Mini/LIVE'
void callback(char* topic, byte* payload, unsigned int length) {
  String message;
  for (unsigned int i = 0; i < length; i++) {
    message += (char)payload[i];
  }

  // Als we "Live?" ontvangen, sturen we direct een teken van leven terug
  if (message == "Live?") {
    client.publish(topic_output, "LIVE OK - BME280 Zolder");
  }
}

// --- FUNCTIE: WIFI SETUP ---
void setup_wifi() {
  delay(10);
  WiFi.mode(WIFI_STA); // Zet ESP in Station-modus (client)
  WiFi.begin(ssid, password);
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
  }
}

// --- FUNCTIE: OTA SETUP ---
void setup_ota() {
  ArduinoOTA.setHostname("D1Mini-Zolder");
  ArduinoOTA.begin();
}

// --- FUNCTIE: MQTT RECONNECT ---
// Zorgt voor automatische verbinding met de broker als deze wegvalt
void reconnect() {
  while (!client.connected()) {
    // Probeer te verbinden met ClientID 'D1Mini2'
    if (client.connect("D1Mini2", "pi", "rpi")) { 
      client.subscribe(topic_input); // Luister weer naar Live? commando's
      client.publish(topic_output, "D1Mini BME280 System Online");
    } else {
      delay(5000); // Wacht 5 seconden voor de volgende poging
    }
  }
}

void setup() {
  Wire.begin(D2, D1); // SDA = D2, SCL = D1

  setup_wifi();
  setup_ota(); 
  
  client.setServer(mqtt_server, 1883);
  client.setCallback(callback);

  // Initialiseer de sensor op I2C adres 0x76
  if (!bme.begin(0x76)) {
    while (1); // Stop als de sensor niet gevonden wordt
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
  
  if (!client.connected()) {
    reconnect();
  }
  client.loop(); // Verwerk MQTT verkeer

  unsigned long now = millis();
  if (now - lastMsg > interval) {
    lastMsg = now;

    // 1. Data uitlezen en omrekenen
    // bme.readPressure() geeft Pascal, delen door 100.0F geeft hPa (millibar)
    float temp = roundf(bme.readTemperature() * 100) / 100;
    float hum  = roundf(bme.readHumidity() * 100) / 100;
    float pres = roundf((bme.readPressure() / 100.0F) * 100) / 100;

    // 2. JSON Object aanmaken (ArduinoJson v5)
    StaticJsonBuffer<200> JSONbuffer; 
    JsonObject& root = JSONbuffer.createObject();
    
    // Deze labels moeten exact overeenkomen met de 'Data splitter Zolder' in Node-RED
    root["BME_TEMP"]  = temp; 
    root["BME_HUM"]   = hum;     
    root["BME_PRESS"] = pres; 

    // 3. Omzetten naar tekst (char array) en verzenden
    char buffer[150];
    root.printTo(buffer, sizeof(buffer));
    client.publish(topic_output, buffer);
  }
}