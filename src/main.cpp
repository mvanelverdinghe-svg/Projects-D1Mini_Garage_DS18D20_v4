#include <Arduino.h>
#include <ArduinoOTA.h>
#include <DallasTemperature.h>
#include <DHT.h>
#include <ESP8266WiFi.h>
#include <MVHealth.h>
#include <MqttManager.h>
#include <MVWiFi.h>
#include <OneWire.h>

#include "secrets.h"

#define DEVICE_NAME "garagesensor"
#define FW_VERSION  "1.0.0"
#define CHIP_TYPE   "ESP8266"

#define DHTTYPE DHT11
#define DHTPIN D1
#define GAR_D_M D5
#define GAR_D_L D6
#define ONE_WIRE_BUS D4

const char* TOPIC_LIVE = "D1MiniG/LIVE";
const char* TOPIC_TEXT = "D1MiniG/TEXT";

const unsigned long SENSOR_INTERVAL_MS = 5000;
const unsigned long HEALTH_INTERVAL_MS = 300000;

DHT dht(DHTPIN, DHTTYPE);
OneWire oneWire(ONE_WIRE_BUS);
DallasTemperature sensors(&oneWire);

WiFiClient wifiClient;
MVWiFi mvWifi(SECRET_SSID, SECRET_PASS);

MqttConfig mqttConfig = {
  SECRET_MQTT,
  1883,
  SECRET_MQTT_USER,
  SECRET_MQTT_PASS,
  "D1Mini",
  "esp/garagesensor",
  5000
};

MqttManager mqttManager(wifiClient, mqttConfig);
MVHealth health(DEVICE_NAME, FW_VERSION, CHIP_TYPE);

float humidity = 0.0f;
float temperature = 0.0f;
unsigned long lastSensorPublish = 0;
unsigned long lastHealthPublish = 0;
bool mqttWasConnected = false;

void mqttCallback(const String& topic, const String& message) {
  Serial.print(F("Message arrived on topic: "));
  Serial.println(topic);
  Serial.print(F("Payload: "));
  Serial.println(message);

  if (topic == TOPIC_LIVE && message == "Live?") {
    mqttManager.publish(TOPIC_TEXT, "LIVE OK");
  }
}

void readDhtSensor() {
  const float newHumidity = dht.readHumidity();
  const float newTemperature = dht.readTemperature();

  if (isnan(newHumidity) || isnan(newTemperature)) {
    Serial.println(F("Failed to read from DHT sensor!"));
    return;
  }

  humidity = newHumidity;
  temperature = newTemperature;

  Serial.print(F("Humidity: "));
  Serial.print(humidity, 2);
  Serial.print(F(" %\tTemperature: "));
  Serial.print(temperature, 2);
  Serial.println(F(" C"));
}

void publishSensorData() {
  const int GDM = digitalRead(GAR_D_M);
  const int GDL = digitalRead(GAR_D_L);

  Serial.print(F("Requesting temperatures..."));
  sensors.requestTemperatures();
  Serial.println(F("DONE"));

  readDhtSensor();

  char jsonMessageBuffer[200];
  snprintf(
    jsonMessageBuffer,
    sizeof(jsonMessageBuffer),
    "{\"GDM\":%d,\"GDL\":%d,\"TEMP1\":%.2f,\"TEMP2\":%.2f,\"DHT_HUM\":%.2f,\"DHT_TEMP\":%.2f}",
    GDM,
    GDL,
    sensors.getTempCByIndex(0),
    sensors.getTempCByIndex(1),
    humidity,
    temperature
  );

  Serial.println(F("Sending message to MQTT topic..."));
  Serial.println(jsonMessageBuffer);

  if (mqttManager.publish(TOPIC_TEXT, jsonMessageBuffer)) {
    Serial.println(F("Success sending MQTT message"));
  } else {
    Serial.println(F("Error sending MQTT message"));
  }
  Serial.println(F("-------------"));
}

void startOta() {
  ArduinoOTA.setHostname("D1Mini_garage");
  ArduinoOTA.setPassword(SECRET_OTA_PASS);

  ArduinoOTA.onStart([]() {
    const String type = ArduinoOTA.getCommand() == U_FLASH ? "sketch" : "filesystem";
    Serial.println("Start updating " + type);
  });
  ArduinoOTA.onEnd([]() {
    Serial.println("\nEnd");
  });
  ArduinoOTA.onProgress([](unsigned int progress, unsigned int total) {
    Serial.printf("Progress: %u%%\r", progress / (total / 100));
  });
  ArduinoOTA.onError([](ota_error_t error) {
    Serial.printf("Error[%u]: ", error);
    if (error == OTA_AUTH_ERROR) Serial.println("Auth Failed");
    else if (error == OTA_BEGIN_ERROR) Serial.println("Begin Failed");
    else if (error == OTA_CONNECT_ERROR) Serial.println("Connect Failed");
    else if (error == OTA_RECEIVE_ERROR) Serial.println("Receive Failed");
    else if (error == OTA_END_ERROR) Serial.println("End Failed");
  });
  ArduinoOTA.begin();
}

void setup() {
  pinMode(GAR_D_M, INPUT_PULLUP);
  pinMode(GAR_D_L, INPUT_PULLUP);

  Serial.begin(115200);
  Serial.println();
  Serial.println(F("Boot Garage Sensor"));

  dht.begin();
  sensors.begin();

  mvWifi.begin();

  mqttManager.setMessageCallback(mqttCallback);
  mqttManager.subscribe(TOPIC_LIVE);
  health.begin(mqttManager);
  mqttManager.begin();

  startOta();
}

void loop() {
  ArduinoOTA.handle();
  mvWifi.loop();
  mqttManager.loop();

  const unsigned long now = millis();
  const bool mqttIsConnected = mqttManager.isConnected();

  if (mqttIsConnected && !mqttWasConnected) {
    mqttManager.publish(TOPIC_TEXT, "D1Mini active");
    if (health.publish()) {
      lastHealthPublish = now;
    }
  }
  mqttWasConnected = mqttIsConnected;

  if (!mvWifi.isConnected() || !mqttIsConnected) {
    return;
  }

  if (now - lastSensorPublish >= SENSOR_INTERVAL_MS) {
    lastSensorPublish = now;
    publishSensorData();
  }

  if (now - lastHealthPublish >= HEALTH_INTERVAL_MS && health.publish()) {
    lastHealthPublish = now;
  }
}
