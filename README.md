# Zolder ESP8266 BME280

D1 Mini ESP8266 Zolder is de code voor een ESP8266 module met BME280 in de zolder/attic.
Het kan OTA geprogrammeerd worden en gebruikt MQTT om data naar een broker te sturen.
Levenscheck (`Live?`) wordt beantwoord met `LIVE OK - BME280 Zolder`.

## Functies
- Meet temperatuur, luchtvochtigheid en luchtdruk via Adafruit BME280.
- Publiceert JSON op MQTT-topic `D1Mini/TEXT`.
- Luistert op MQTT-topic `D1Mini/LIVE` voor heartbeat (antwoord `LIVE OK - BME280 Zolder`).
- Arduino OTA firmware update via netwerk met hostname `D1Mini-Zolder`.
- Herconnect logica voor WiFi/MQTT met retry interval en reconnect logs.
- Verhoogde stabiliteit: IIR filter + 16x sampling op druk.
- Heapvriendelijke callback (geen Arduino String concat voor MQTT payload).

## Benodigde setup
- `include/secrets.h` met:
  - `SECRET_SSID`, `SECRET_PASS`, `SECRET_MQTT`
  - optioneel: `SECRET_MQTT_USER`, `SECRET_MQTT_PASS`
- I2C op `D2`=SDA en `D1`=SCL.

## Build
```bash
pio run
```

## Flash
```bash
pio run --target upload
```

## Verifiëren
- Serial: 115200 baud.
- MQTT topic data voorbeeld: `{ "BME_TEMP": 20.87, "BME_HUM": 49.40, "BME_PRESS": 1016.34 }`.

