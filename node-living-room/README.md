# Smart Home IoT Node — Living Room (`node-living-room`)

![Platform](https://img.shields.io/badge/Platform-ESP32%20DevKit-E7352C?logo=espressif&logoColor=white)
![Framework](https://img.shields.io/badge/ESP--IDF-6.0.1-007ACC)
![Build](https://img.shields.io/badge/Build-PlatformIO-F5822A?logo=platformio&logoColor=white)
![Protocol](https://img.shields.io/badge/Protocol-MQTT%20(Bidirectional)-660066?logo=eclipse-mosquitto&logoColor=white)
![Static Analysis](https://img.shields.io/badge/cppcheck-0%20High%20%7C%200%20Med-2EA043)
![Unit Tests](https://img.shields.io/badge/Unity%202.6.1-6%2F6%20Passed-2EA043)

A **hybrid ESP32 sensor and actuator node** built with **PlatformIO**, **ESP-IDF**, and **FreeRTOS**. Serving as the primary node in a four-room smart home system, it demonstrates **bidirectional MQTT communication**—streaming ambient sensor telemetry to InfluxDB/Grafana while simultaneously subscribing to remote curtain commands that drive an **SG90 servo motor**.

## System Architecture

```mermaid
flowchart LR
    subgraph Node["ESP32 Living Room Node (Hybrid)"]
        S1["DHT11 (GPIO 4)"]
        S2["PIR Motion (GPIO 27)"]
        S3["Digital LDR (GPIO 26)"]
        FW["ESP-IDF / FreeRTOS Firmware"]
        ACT["SG90 Servo (GPIO 18 / 5V VIN)"]
        S1 --> FW
        S2 --> FW
        S3 --> FW
        FW -->|"PWM Signal"| ACT
    end

    FW -->|"Telemetry Publish<br/>smart-home/sensors/living_room"| MQ["Mosquitto Broker (Railway)"]
    FW -->|"Status Publish<br/>smart-home/living-room/curtains/status"| MQ
    MQ -->|"Command Subscribe<br/>smart-home/living-room/curtains/set"| FW
    MQ --> TG["Telegraf"]
    TG --> IDB["InfluxDB 2.7<br/>smart_home_bucket"]
    IDB --> GF["Grafana Dashboard<br/>Live Room Status Summary"]
```

## Hardware & Pin Mapping

| Component | ESP32 Pin | Signal Type | Function / Logic |
| :--- | :--- | :--- | :--- |
| **DHT11** | `GPIO 4` | Digital | Temperature (`°C`) and relative humidity (`%`) |
| **PIR Motion Sensor** | `GPIO 27` | Digital Input | `1` = Detected, `0` = Not Detected |
| **Digital LDR Module** | `GPIO 26` | Digital Input | `1` = Bright, `0` = Dark |
| **SG90 Servo (Signal)** | `GPIO 18` | PWM Output | Curtain angle control (`0°` Closed / `90°` Open) |
| **SG90 Servo (Power / GND)** | `VIN` / `GND` | 5 V Supply | Direct 5 V power rail and common ground |

> **Power Wiring Note:** Connect the SG90 red power wire to **`VIN` (5 V)**—never `3V3`—and power the ESP32 directly from a laptop USB port (or a separate 5 V supply with shared `GND`) to avoid brownout resets during servo actuation.

## MQTT Topics & Protocol

> **Naming Convention:** Telemetry uses an **underscore** (`living_room`), while curtain control topics use a **hyphen** (`living-room`).

| Direction | Topic | Payload Type | Description |
| :--- | :--- | :--- | :--- |
| **Publish** | `smart-home/sensors/living_room` | InfluxDB Line Protocol | Ambient sensor telemetry and Wi-Fi `rssi` |
| **Subscribe** | `smart-home/living-room/curtains/set` | `raw` (case-sensitive) | Remote actuator trigger (`OPEN_CURTAINS` / `CLOSE_CURTAINS`) |
| **Publish** | `smart-home/living-room/curtains/status` | `raw` | Current curtain state (`OPEN` / `CLOSED`) |

### Telemetry Payload Format

```text
smart_home,room=living_room temperature=31.2,humidity=65.0,motion=1i,light=1i,rssi=-58i
```

### Curtain Actuator Commands

| Command (`raw`, no quotes) | Servo Action | Broker Status | Auto-Close Behavior |
| :--- | :--- | :--- | :--- |
| `OPEN_CURTAINS` | Rotates SG90 to `90°` | `OPEN` | Automatically returns to `0°` (`CLOSED`) after **10 seconds** |
| `CLOSE_CURTAINS` | Immediately rotates SG90 to `0°` | `CLOSED` | Overrides any active open timer |

*(Servo actuation is MQTT-driven to demonstrate bidirectional cloud-to-device control alongside concurrent sensor publishing.)*

## Project Structure

```text
node-living-room/
├── lib/
│   └── smart_home_logic/
│       ├── smart_home_logic.h      # Pure C interface for command, PWM, and payload logic
│       └── smart_home_logic.c      # Platform-independent logic implementation
├── src/
│   └── main.c                      # ESP-IDF firmware (sensors, MQTT, SG90 PWM control)
├── test/
│   └── test_smart_home/
│       └── test_smart_home.c       # Unity test suite (host/ESP32 portable via ESP_PLATFORM)
├── cppcheck_report.txt             # Saved static analysis report
├── unit_test_report.txt            # Saved Unity unit test execution log
├── platformio.ini                  # ESP-IDF PlatformIO configuration (esp32dev)
└── README.md                       # Node documentation
```

## Build, Flash & Monitor

1. Configure your Wi-Fi SSID/password and Railway MQTT broker credentials (`<MQTT_HOST>`, `<MQTT_PORT>`, `<MQTT_USER>`, `<MQTT_PASS>`) in `src/main.c` before building.
2. Flash and monitor the board on `COM5` (or your active serial port):

```powershell
# Build and upload firmware
pio run -t upload --upload-port COM5

# Open serial monitor
pio device monitor -p COM5 -b 115200
```

## Code Quality & Automated Verification

### Static Code Analysis (`cppcheck`)

Executed against `src/` via `pio check -d node-living-room --fail-on-defect=high`:

* **Status:** `PASSED` in `0.30s` (`00:00:00.296`)
* **Defect Summary:** `0 HIGH` · `0 MEDIUM` · `1 LOW`
* **Finding:** `src/main.c:207` — `[low:style]` `constVariablePointer` hint on `event` (non-blocking)

### Unit Testing (`Unity@2.6.1`, Native Host Environment)

The pure C logic module (`lib/smart_home_logic/`) is validated using **PlatformIO + Unity** in a host-native environment (`-e native`), keeping ESP32 flash memory untouched. Re-running requires adding the `[env:native]` block (`platform = native`, `test_framework = unity`) to `platformio.ini`.

* **Result:** `6 test cases: 6 succeeded` in `00:00:09.222` (`PASSED`)

| Test Case | What It Verifies | Status |
| :--- | :--- | :--- |
| `test_parse_curtain_command_valid` | Accepts exact `OPEN_CURTAINS` and `CLOSE_CURTAINS` commands | `PASSED` |
| `test_parse_curtain_command_invalid` | Rejects malformed, lowercase, trailing, empty, and `NULL` inputs | `PASSED` |
| `test_curtain_angle_to_pulse_us` | Maps `0°–180°` to `500–2400 µs` (`90°` → `1450 µs`) and clamps out-of-range angles | `PASSED` |
| `test_build_influx_payload_valid` | Formats exact InfluxDB line-protocol strings for `living_room` | `PASSED` |
| `test_build_influx_payload_truncation_guard` | Returns `-1` safely when the output buffer is too small | `PASSED` |
| `test_sensor_state_labels` | Maps binary PIR/LDR values to human-readable status strings | `PASSED` |

## Security Note

Never commit live Wi-Fi passwords, MQTT usernames/passwords, or active Railway proxy URLs to a public repository. Keep environment credentials local or inject them through an ignored configuration header.
