 //*****************************************************
// D1Mini Garage ESP application with measurement of :
//Garage D1MiniG = 192.168.1.42
//Hostname      = ESP-A4201E
//MAC           = 5C:CF:7F:A4:20:1E
//MQTT topic    = D1MiniG/TEXT
//LIVE topic    = D1MiniG/LIVE
// Gar_d_M, Gar_d_L, 2x DS18B20
// Wifi, MQTT, RS232 (115.2k)
// Plaats: Garage
// Last mod: OTA
// Last mod: MVE 18-4-2020
//*****************************************************

#include <ArduinoOTA.h>
#include "secrets.h"
#include <OneWire.h>
#include <DallasTemperature.h>
//#include <ArduinoJson.h>
#include <DHT.h>
#include <PubSubClient.h>
#include <ESP8266WiFi.h>
#include <ESP8266mDNS.h>
#include <WiFiUdp.h>

//********************************************
// used pins on D1Mini
// initiate variables
//********************************************

#define DHTTYPE DHT11   // DHT Shield uses DHT 11
#define DHTPIN D1       // DHT11 uses pin D1
#define Gar_d_M D5 // GPIO 14 or D5 for Gar_d_M  
#define Gar_d_L D6 // GPIO 12 or D6 for Gar_d_L
#define ONE_WIRE_BUS D4


char* topic1 = "D1MiniG/GDM";     //  topic for Gar_d_M message to mqtt server
char* topic2 = "D1MiniG/GDL";     //  topic for Gar_d_L message to mqtt server
char* topic3 = "D1MiniG/LIVE";     //  topic for TEMP traffic to mqtt server
char* topic4 = "D1MiniG/TEXT";    //  topic for LIVE message from mqtt server
char* server = (char*)SECRET_MQTT;

DHT dht(DHTPIN, DHTTYPE);


float humidity, temperature;                 // Raw float values from the sensor
char str_humidity[10], str_temperature[10];  // Rounded sensor values and as strings

// Generally, you should use "unsigned long" for variables that hold time
unsigned long previousMillis = 0;            // When the sensor was last read
const long interval = 2000;                  // Wait this long until reading again

// Existing WiFi network
const char* ssid = SECRET_SSID;
const char* password = SECRET_PASS;
 
// Setup a oneWire instance to communicate with any OneWire devices (not just Maxim/Dallas temperature ICs)
OneWire oneWire(ONE_WIRE_BUS);

// Pass our oneWire reference to Dallas Temperature. 
DallasTemperature sensors(&oneWire);


char message_buff[100];   // initialize storage buffer (i haven't tested to this capacity.)


//*** void Function Declarations ***

void callback(char* topic, byte* payloadx, unsigned int length);

WiFiClient wifiClient;
PubSubClient client(server, 1883, callback, wifiClient);

/*
 *  Definition of functions 
*/

void connect_Wifi(void){

    WiFi.begin(ssid, password);
 
    while (WiFi.status() != WL_CONNECTED) {
      delay(500);
      Serial.println("Connecting to WiFi..");
    }
 
    Serial.println("Connected to the WiFi network on IP:");
    Serial.println(WiFi.localIP());
    Serial.print("Connecting to ");
    Serial.print(server);
    Serial.println(" as D1Mini");
}

void begin_MQTT(void){

  //  connection to MQTT broker script.  

   if (client.connect("D1Mini","pi","rpi")) {

    Serial.println("Connected to MQTT broker");

    client.subscribe(topic3); //D1MiniG/LIVE
    client.publish(topic4,"D1Mini active");   //D1MiniG/TEXT
    Serial.print("Topic is:  ");
    Serial.println(topic4);
   }
   else {
    Serial.println("MQTT connect failed");
    Serial.println("Will reset and try again...");
    abort();
   }
}

void callback(char* topic, byte* payloadx, unsigned int length) {

// calback function is reacting on incoming messages from other MQTT participants

  int i = 0;

  Serial.println("Message arrived:  topic: " + String(topic));
  Serial.println("Length: " + String(length,DEC));
  
  // create character buffer with ending null terminator (string)
  for(i=0; i<length; i++) {
    message_buff[i] = payloadx[i];
  }

  message_buff[i] = '\0';
  String msgString = String(message_buff);
  Serial.println("Payload: " + msgString);

  if (msgString="Live?"){
  client.publish(topic4, "LIVE OK");
  };

} //callback

void read_sensor() {
  // Wait at least 2 seconds seconds between measurements.
  // If the difference between the current time and last time you read
  // the sensor is bigger than the interval you set, read the sensor.
  // Works better than delay for things happening elsewhere also.
  unsigned long currentMillis = millis();

  if (currentMillis - previousMillis >= interval) {
    // Save the last time you read the sensor
    previousMillis = currentMillis;

    // Reading temperature and humidity takes about 250 milliseconds!
    // Sensor readings may also be up to 2 seconds 'old' (it's a very slow sensor)
    //DHT.read22(DHTPIN);
    
    humidity = dht.readHumidity();        // Read humidity as a percent
    temperature = dht.readTemperature();  // Read temperature as Celsius

    // Check if any reads failed and exit early (to try again).
    if (isnan(humidity) || isnan(temperature)) {
      Serial.println("Failed to read from DHT sensor!");
      return;
    }

    // Convert the floats to strings and round to 2 decimal places
    dtostrf(humidity, 1, 2, str_humidity);
    dtostrf(temperature, 1, 2, str_temperature);

    Serial.print("Humidity: ");
    Serial.print(str_humidity);
    Serial.print(" %\t");
    Serial.print("Temperature: ");
    Serial.print(str_temperature);
    Serial.println(" C");
  }
}

void start_OTA (void) {
  // Port defaults to 3232
  // ArduinoOTA.setPort(3232);

  // Hostname defaults to esp3232-[MAC]
   ArduinoOTA.setHostname("D1Mini_garage");

  // No authentication by default
  ArduinoOTA.setPassword(SECRET_OTA_PASS);

  // Password can be set with it's md5 value as well
  // MD5(admin) = 21232f297a57a5a743894a0e4a801fc3
  // ArduinoOTA.setPasswordHash("21232f297a57a5a743894a0e4a801fc3");

  ArduinoOTA.onStart([]() {
    String type;
    if (ArduinoOTA.getCommand() == U_FLASH)
      type = "sketch";
    else // U_SPIFFS
      type = "filesystem";

    // NOTE: if updating SPIFFS this would be the place to unmount SPIFFS using SPIFFS.end()
    Serial.println("Start updating " + type);
  });
  ArduinoOTA.onEnd([]() {
    Serial.println("\nEnd");
  });
  ArduinoOTA.onProgress([](unsigned int progress, unsigned int total) {
    Serial.printf("Progress: %u%%\r", (progress / (total / 100)));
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


/*
 * Setup function  
*/


void setup() {


    pinMode(Gar_d_M, INPUT_PULLUP);   // i am using gpio 14 as input for Garage Marc
    pinMode(Gar_d_L, INPUT_PULLUP);   // i am using gpio 12 as input for Garage Laura
 
    Serial.begin(115200);
    Serial.println();
    connect_Wifi();
    begin_MQTT();
    dht.begin();
    start_OTA();
    sensors.begin(); // Start up the library DallasTemperature
}

/*
 * Loop function
*/

void loop() {

    ArduinoOTA.handle();
    
// connect Wifi if not connected

  if (WiFi.status() != WL_CONNECTED) {
    delay(500);
    ESP.restart();
  }
  // connect MQTT if not connected

  if (client.state()!= MQTT_CONNECTED) {
    delay(2);
    client.disconnect();   
    begin_MQTT();
  }  
  
// read different values from PIR & DHT11 

     int GDM=digitalRead(Gar_d_M); // read Gar_dM and act if status changed
     int GDL=digitalRead(Gar_d_L); // read Gar_dL and act if status changed

  // call sensors.requestTemperatures() to issue a global temperature 
  // request to all devices on the bus
      Serial.print("Requesting temperatures...");
      sensors.requestTemperatures(); // Send the command to get temperatures
      Serial.println("DONE");

   // Initial read DHT22
      read_sensor(); 
  
  char JSONmessageBuffer[200];

snprintf(
  JSONmessageBuffer,
  sizeof(JSONmessageBuffer),
  "{\"GDM\":%d,\"GDL\":%d,\"TEMP1\":%.2f,\"TEMP2\":%.2f,\"DHT_HUM\":%.2f,\"DHT_TEMP\":%.2f}",
  GDM,
  GDL,
  sensors.getTempCByIndex(0),
  sensors.getTempCByIndex(1),
  humidity,
  temperature
);
	  Serial.println("Sending message to MQTT topic..");
		Serial.println(JSONmessageBuffer);
 

   if (client.publish(topic4, JSONmessageBuffer) == true) {
      Serial.println("Success sending MQTT message");
    } else {
      Serial.println("Error sending MQTT message");
	  }
   client.loop();
   Serial.println("-------------");
   delay(5000);
}
 // loop