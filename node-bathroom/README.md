# Smart Home IoT Node — Bathroom (`node-bathroom`)

![Platform](https://img.shields.io/badge/Platform-ESP32%20DevKit-E7352C?logo=espressif&logoColor=white)
![Framework](https://img.shields.io/badge/ESP--IDF-6.0.1-007ACC)
![Build](https://img.shields.io/badge/Build-PlatformIO-F5822A?logo=platformio&logoColor=white)
![Protocol](https://img.shields.io/badge/Protocol-MQTT-660066?logo=eclipse-mosquitto&logoColor=white)
![Database](https://img.shields.io/badge/Time%20Series-InfluxDB%202.7-22ADF6?logo=influxdb&logoColor=white)
![Dashboard](https://img.shields.io/badge/Dashboard-Grafana-F46800?logo=grafana&logoColor=white)

An **ESP32-based environmental and occupancy sensor node** built with **PlatformIO**, **ESP-IDF**, and **FreeRTOS**. Part of a four-room distributed smart home telemetry system, this node tracks bathroom temperature, elevated humidity levels, motion events, ambient lighting state, and Wi-Fi signal strength (`rssi`) in real time.

## System Architecture

```mermaid
flowchart LR
    subgraph Node["ESP32 Bathroom Node"]
        S1["DHT11 (GPIO 4)"]
        S2["PIR Motion (GPIO 27)"]
        S3["Digital LDR (GPIO 26)"]
        FW["ESP-IDF / FreeRTOS Firmware"]
        S1 --> FW
        S2 --> FW
        S3 --> FW
    end

    FW -->|"MQTT Publish<br/>smart-home/sensors/bathroom"| MQ["Mosquitto Broker (Railway)"]
    MQ --> TG["Telegraf"]
    TG --> IDB["InfluxDB 2.7<br/>smart_home_bucket"]
    IDB --> GF["Grafana Dashboard<br/>Live Room Status Summary"]
```

## Hardware & Pin Mapping

| Component | ESP32 Pin | Signal Type | Logic / Output |
| :--- | :--- | :--- | :--- |
| **DHT11** | `GPIO 4` | Digital | Temperature (`°C`) and relative humidity (`%`) |
| **PIR Motion Sensor** | `GPIO 27` | Digital Input | `1` = Detected, `0` = Not Detected |
| **Digital LDR Module** | `GPIO 26` | Digital Input | `1` = Bright, `0` = Dark |

## MQTT & Telemetry Schema

* **Broker:** Railway-hosted Eclipse Mosquitto (authenticated TCP proxy; configure host and credentials locally)
* **MQTT Client Component:** `espressif/mqtt` (`1.2.0`)
* **Publish Topic:** `smart-home/sensors/bathroom`
* **InfluxDB Bucket:** `smart_home_bucket`
* **Measurement / Tag:** `smart_home,room=bathroom`
* **Payload Format (InfluxDB Line Protocol):**

```text
smart_home,room=bathroom temperature=28.0,humidity=86.6,motion=0i,light=0i,rssi=-62i
```
*(Illustrative temperature/`rssi` values matching the live bathroom payload structure.)*

| Field | InfluxDB Type | Description |
| :--- | :--- | :--- |
| `temperature` | Float | Ambient room temperature in `°C` |
| `humidity` | Float | Relative humidity in `%` |
| `motion` | Integer (`i`) | Binary occupancy flag (`1` = Detected, `0` = Not Detected) |
| `light` | Integer (`i`) | Binary ambient light flag (`1` = Bright, `0` = Dark) |
| `rssi` | Integer (`i`) | ESP32 Wi-Fi signal strength in `dBm` |

## Project Structure

```text
node-bathroom/
├── src/
│   └── main.c              # Sensor acquisition, Wi-Fi, and MQTT publishing firmware
├── platformio.ini          # ESP-IDF PlatformIO configuration (esp32dev)
└── README.md               # Node documentation
```

## Build, Flash & Monitor

1. Configure your Wi-Fi SSID/password and Railway MQTT broker credentials (`<MQTT_HOST>`, `<MQTT_PORT>`, `<MQTT_USER>`, `<MQTT_PASS>`) in `src/main.c` before building.
2. Flash and monitor the board using PlatformIO CLI (replace `<PORT>` with your active COM port):

```powershell
# Build and upload firmware
pio run -t upload --upload-port <PORT>

# Open serial monitor
pio device monitor -p <PORT> -b 115200
```

## Integration with Grafana

Once powered on, telemetry from `node-bathroom` streams concurrently with the Bedroom, Kitchen, and Living Room nodes into InfluxDB 2.7 (`smart_home_bucket`), populating both its dedicated metric trend graphs and its row in the multi-room **Live Room Status Summary** table panel (`range`, `last()`, `toFloat()`, `group()`, `pivot()`).

## Security Note

Never commit live Wi-Fi passwords, MQTT usernames/passwords, or active Railway proxy URLs to a public repository. Keep environment credentials local or inject them through an ignored configuration header.
