# D1 Mini garagesensor

ESP8266 D1 Mini voor het uitlezen van twee garagecontacten, twee DS18B20-temperatuursensoren en een DHT11. De firmware gebruikt de centrale MV_ESP 1.1.0-bibliotheek voor WiFi, MQTT en health-monitoring.

## Hardware

| Functie | Pin |
|---|---|
| DHT11 | D1 |
| Garagecontact Marc (`GDM`) | D5, `INPUT_PULLUP` |
| Garagecontact Laura (`GDL`) | D6, `INPUT_PULLUP` |
| Twee DS18B20-sensoren | D4, OneWire |

## Functionaliteit

- Automatische WiFi-reconnect via `MVWiFi`.
- Automatische MQTT-reconnect en herstel van subscriptions via `MqttManager`.
- MVHealth met retained online-status en healthdata.
- Niet-blokkerende planning met `millis()`; sensordata wordt iedere vijf seconden gepubliceerd.
- Arduino OTA met hostname `D1Mini_garage`.
- Compatibiliteit met de bestaande MQTT-topics en sensorpayload.

## MQTT

### Bestaande interface

Sensordata en tekstberichten worden gepubliceerd op:

```text
D1MiniG/TEXT
```

De sensor luistert op:

```text
D1MiniG/LIVE
```

Een payload `Live?` wordt op `D1MiniG/TEXT` beantwoord met `LIVE OK`. Na elke MQTT-verbinding wordt daar ook `D1Mini active` gepubliceerd.

De sensorpayload blijft exact dit formaat gebruiken:

```json
{"GDM":0,"GDL":1,"TEMP1":12.34,"TEMP2":13.45,"DHT_HUM":68.00,"DHT_TEMP":14.20}
```

### MVHealth

| Topic | Gebruik |
|---|---|
| `esp/garagesensor/status` | Retained `ONLINE`/`OFFLINE` |
| `esp/garagesensor/health` | Retained JSON-healthdata |
| `esp/garagesensor/health/cmd` | Payload `PING` vraagt onmiddellijke healthdata op |

Healthdata wordt bij iedere MQTT-verbinding en daarna om de vijf minuten gepubliceerd.

## Configuratie

Kopieer `include/secrets.h.example` naar `include/secrets.h` en vul de lokale waarden in. `secrets.h` is uitgesloten van Git.

De centrale bibliotheek wordt verwacht in:

```text
/mnt/data-share/Projects/Framework/MV_ESP
```

## Build en upload

```bash
pio run
pio run --target upload
```

De seriële monitor gebruikt 115200 baud.
