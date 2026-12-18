<div align="center">


# Smart Home ESP32 IoT System (`smart-home-esp32-iot`)

![Platform](https://img.shields.io/badge/Platform-ESP32%20DevKit%20(x4)-E7352C?logo=espressif&logoColor=white)
![Framework](https://img.shields.io/badge/ESP--IDF-6.0.1%20%7C%20FreeRTOS-007ACC)
![Build](https://img.shields.io/badge/Build-PlatformIO-F5822A?logo=platformio&logoColor=white)
![Protocol](https://img.shields.io/badge/Protocol-MQTT%20(Bidirectional)-660066?logo=eclipse-mosquitto&logoColor=white)
![Database](https://img.shields.io/badge/Time%20Series-InfluxDB%202.7-22ADF6?logo=influxdb&logoColor=white)
![Dashboard](https://img.shields.io/badge/Dashboard-Grafana-F46800?logo=grafana&logoColor=white)
![Static Analysis](https://img.shields.io/badge/cppcheck-6%2F6%20Files%20Clean-2EA043)
![Unit Tests](https://img.shields.io/badge/Unity%202.6.1-6%2F6%20Passed-2EA043)
</div>

<br>

**Authors:**  
Shyane Novelle R. Canayan  
Miche Louie B. Acompañado  
Emmery Mendoza  

**Program:** BS Computer Applications — Mindanao State University – Iligan Institute of Technology (MSU-IIT)  
**Course:** BCA152 – Microcontrollers  
**Instructor:** Asst. Prof. Paul Rodolf P. Castor, M.Sc.

---

A **four-node distributed Internet of Things (IoT) smart home monitoring and remote-control system** built with **native ESP-IDF**, **FreeRTOS**, and **PlatformIO** (no Arduino framework). Four independent ESP32 boards monitor room-level temperature, humidity, motion, light, and Wi-Fi signal strength (`rssi`), streaming timestamped records to **InfluxDB 2.7** and **Grafana**, while the Living Room node adds **bidirectional MQTT actuator control** driving an SG90 servo motor.

Developed as **Project No. 3** for **BCA152 — Microcontrollers** at **Mindanao State University – Iligan Institute of Technology (MSU-IIT)**.

---

## Project Objectives

* Design and wire **four independent ESP32 sensing nodes** (`bathroom`, `bedroom`, `kitchen`, and `living_room`).
* Implement modular **native ESP-IDF (`app_main`) firmware** with FreeRTOS task separation and graceful Wi-Fi/MQTT fault recovery.
* Stream distinguishable, room-tagged telemetry into **InfluxDB 2.7** using Line Protocol via a cloud-hosted **Mosquitto + Telegraf** pipeline.
* Visualize live status and historical room comparisons in a unified **Grafana** dashboard with threshold alerting.
* Execute validated **remote MQTT servo actuation** on the Living Room node with automatic return and non-blocking sensor monitoring.
* Verify logic and code quality with **Cppcheck static analysis** and **Unity unit tests**, documented in a reproducible GitHub repository.

---

## System Architecture

```mermaid
flowchart LR
    subgraph Nodes["Four Physical ESP32 Nodes (ESP-IDF / FreeRTOS)"]
        B["node-bathroom<br/>DHT11 · PIR · LDR"]
        BR["node-bedroom<br/>DHT11 · PIR · LDR"]
        K["node-kitchen<br/>DHT11 · PIR · LDR"]
        LR["node-living-room (Hybrid)<br/>DHT11 · PIR · LDR · SG90 Servo"]
    end

    subgraph Cloud["Cloud Pipeline (Railway-Hosted)"]
        MQ["Eclipse Mosquitto<br/>MQTT Broker"]
        TG["Telegraf<br/>MQTT Consumer"]
        IDB["InfluxDB 2.7<br/>smart_home_bucket"]
    end

    subgraph UI["Monitoring & Control"]
        GF["Grafana Dashboard<br/>Live Room Status Summary + Trends + Alert"]
        CLI["MQTT Control Client<br/>(Desktop / Mobile)"]
    end

    B -->|"smart-home/sensors/bathroom"| MQ
    BR -->|"smart-home/sensors/bedroom"| MQ
    K -->|"smart-home/sensors/kitchen"| MQ
    LR -->|"smart-home/sensors/living_room"| MQ
    LR -->|"smart-home/living-room/curtains/status"| MQ

    CLI -->|"OPEN_CURTAINS / CLOSE_CURTAINS"| MQ
    MQ -->|"smart-home/living-room/curtains/set"| LR

    MQ --> TG
    TG --> IDB
    IDB --> GF
```

---

## Hardware Bill of Materials & Deviations

| Room / Node | ESP32 DevKit | Temp/Humidity | PIR Motion | Digital LDR | SG90 Servo | Node Directory |
| :--- | :---: | :---: | :---: | :---: | :---: | :--- |
| **Bathroom** | 1 | 1× DHT11* | 1 | 1 | 0 | [`node-bathroom/`](./node-bathroom/) |
| **Bedroom** | 1 | 1× DHT11* | 1 | 1 | 0 | [`node-bedroom/`](./node-bedroom/) |
| **Kitchen** | 1 | 1× DHT11* | 1 | 1 | 0 | [`node-kitchen/`](./node-kitchen/) |
| **Living Room** | 1 | 1× DHT11* | 1 | 1 | 1 | [`node-living-room/`](./node-living-room/) |
| **Total** | **4** | **4** | **4** | **4** | **1** | — |

*\*Documented Component & Application Notes:*
* **DHT11 Substitution (in place of DHT22):** The lab specification lists DHT22 sensors. **DHT11** modules were used due to hardware availability. Both expose digital temperature (`°C`) and relative humidity (`%`) data compatible with ESP32 3.3 V GPIO logic, with DHT11 having narrower measurement range and lower resolution/accuracy (noted under System Limitations).
* **Remote Actuator Adaptation (Curtains / Simulated Access Control):** Rather than a physical lock, the Living Room SG90 servo demonstrates **remote MQTT-driven curtain actuation** (`OPEN_CURTAINS` / `CLOSE_CURTAINS`) with exact payload validation, an automatic 10-second return to resting position (`0°`), and uninterrupted sensor logging. This prototype is strictly for IoT demonstration and not a security-rated lock.

---

## Shared Pin Mapping & Power Notes

| Component | ESP32 Pin | Direction / Type | Signal / Logic | Applies To |
| :--- | :--- | :--- | :--- | :--- |
| **DHT11 Data** | `GPIO 4` | Digital | Temperature (`°C`), Relative Humidity (`%`) | All 4 nodes |
| **PIR Motion Sensor** | `GPIO 27` | Digital Input | `1` = Detected, `0` = Not Detected | All 4 nodes |
| **Digital LDR Module** | `GPIO 26` | Digital Input | `1` = Bright, `0` = Dark | All 4 nodes |
| **SG90 Servo Signal** | `GPIO 18` | PWM Output | `0°` (`500 µs`) Closed / `90°` (`1450 µs`) Open | Living Room only |
| **SG90 Power / Ground** | `VIN` (5 V) / `GND` | Power Rail | Direct 5 V supply with shared `GND` | Living Room only |

> **Electrical Safety:** Never power the SG90 servo from the ESP32 `3V3` pin or feed unverified 5 V logic directly into ESP32 GPIO pins. Power the SG90 from `VIN` (5 V) on a direct laptop USB port or external 5 V supply sharing a common `GND`.

---

## FreeRTOS Architecture

Each node uses native **ESP-IDF (`app_main`)** with FreeRTOS tasks isolating sensor sampling, telemetry publishing, and (on the Living Room node) MQTT curtain actuation.

| Task / Mechanism | Purpose | Priority | Stack Size | Period / Trigger | Sync / IPC |
| :--- | :--- | :---: | :---: | :---: | :--- |
| `sensor_task` | Reads DHT11 (every 2 s), PIR, and LDR (every 1 s); filters invalid reads | `5` | `4096` B | `1000 ms` (`SENSOR_READ_PERIOD_MS`) | `xQueueOverwrite` on `sensor_queue` (size 1) |
| `mqtt_publish_task` | Formats Line Protocol and publishes to Mosquitto | `4` | `4096` B | `2000 ms` (`MQTT_PUB_PERIOD_MS`) | `xQueuePeek` on `sensor_queue` |
| `servo_task` *(Living Room)* | Validates `curtains/set` commands and drives SG90 PWM + 10 s auto-close | `6` | `3072` B | Event-driven (`10000 ms` auto-close) | `xQueueReceive` on `servo_queue` (size 5) |

---

## MQTT Protocol & InfluxDB 2.7 Schema

* **Broker:** Railway-hosted **Eclipse Mosquitto** (authenticated TCP proxy; configure host, port, username, and password locally—never commit live credentials).
* **MQTT Client:** `espressif/mqtt` (`1.2.0`)
* **Ingestion Backend:** Mosquitto → **Telegraf** → **InfluxDB 2.7** 

### Topics

| Direction | Topic | Payload Format | Notes |
| :--- | :--- | :--- | :--- |
| **Publish** | `smart-home/sensors/bathroom` | InfluxDB Line Protocol | Periodic telemetry + `rssi` |
| **Publish** | `smart-home/sensors/bedroom` | InfluxDB Line Protocol | Periodic telemetry + `rssi` |
| **Publish** | `smart-home/sensors/kitchen` | InfluxDB Line Protocol | Periodic telemetry + `rssi` |
| **Publish** | `smart-home/sensors/living_room` | InfluxDB Line Protocol | Uses **underscore** (`living_room`) |
| **Subscribe** | `smart-home/living-room/curtains/set` | `raw` (case-sensitive) | Uses **hyphen** (`living-room`) |
| **Publish** | `smart-home/living-room/curtains/status` | `raw` | `OPEN` / `CLOSED` |

### Line Protocol Schema

```text
smart_home,room=<name> temperature=<val>,humidity=<val>,motion=<val>i,light=<val>i,rssi=<val>i
```

**Example Payloads:**
```text
smart_home,room=bathroom temperature=28.0,humidity=86.6,motion=0i,light=0i,rssi=-62i
smart_home,room=bedroom temperature=26.0,humidity=58.0,motion=0i,light=0i,rssi=-56i
smart_home,room=kitchen temperature=29.5,humidity=68.0,motion=1i,light=1i,rssi=-60i
smart_home,room=living_room temperature=31.2,humidity=65.0,motion=1i,light=1i,rssi=-58i
```

### Living Room Servo Command Mapping

| Command (`raw`, case-sensitive) | SG90 Action | Status Published | Auto-Return |
| :--- | :--- | :--- | :--- |
| `OPEN_CURTAINS` | Rotates to `90°` (`1450 µs`) | `OPEN` | Automatically returns to `0°` (`CLOSED`) after **10 s** |
| `CLOSE_CURTAINS` | Immediately rotates to `0°` (`500 µs`) | `CLOSED` | Cancels/overrides active open state |
| Any malformed / unexpected payload | Ignored (no actuation) | None | Logged for diagnostics |

---

## Grafana Dashboard

* **Dashboard Export:** [`dashboard-grafana/`](./dashboard-grafana/) *(store sanitized JSON export with secrets stripped)*
* **Panels Included:**
  * **Live Room Status Summary** table (`range`, `last()`, `toFloat()`, `group()`, `pivot()`) comparing all 4 rooms side by side.
  * **Temperature (`°C`)**, **Humidity (`%`)**, **Motion (`Detected`/`Not Detected` or `1`/`0`)**, and **Light (`Bright`/`Dark` or `1`/`0`)** time-series views with date/time selector.
  * **Alert Rule:** Threshold-based Grafana alerting configured on room telemetry (e.g., high temperature / environmental anomaly) to notify when readings exceed safe operating bounds.

---

## Repository Structure

```text
smart-home-esp32-iot/
├── dashboard-grafana/              # Grafana dashboard export (smart_home_dashboard.json)
├── node-bathroom/                  # Bathroom ESP32 firmware & node README
├── node-bedroom/                   # Bedroom ESP32 firmware & node README
├── node-kitchen/                   # Kitchen ESP32 firmware & node README
├── node-living-room/               # Living Room hybrid node firmware, servo logic & README
├── testing/                        # Host-native Unity tests, Cppcheck & reports
│   ├── lib/smart_home_logic/       # Shared testable logic (payloads, servo math, labels)
│   ├── reports/                    # Saved static analysis & unit test logs
│   │   ├── cppcheck_all_nodes.txt
│   │   └── unit_test_all_nodes.txt
│   ├── test/test_all_nodes/        # Unity test suite
│   ├── platformio.ini
│   └── run_checks.ps1              # One-command cppcheck + Unity runner script
├── .gitignore
├── LICENSE
└── README.md
```

---

## Setup, Build & Flash

### Prerequisites
* **Visual Studio Code** with **PlatformIO IDE** extension (`framework = espidf`, **ESP-IDF 6.0.1**)
* **GCC (MinGW-w64)** on `PATH` for running native unit tests on Windows
* **MQTT Client** (e.g., MQTT Explorer or mobile MQTT client)
* **Railway / InfluxDB 2.7 / Grafana** deployment credentials (kept local)

### Configuration (No Secrets in Git)
Before flashing each board, provide local Wi-Fi and MQTT broker settings using placeholders (recommended via an ignored `src/secrets.h` or `config.h` header):
* `WIFI_SSID` / `WIFI_PASSWORD`
* `MQTT_HOST` / `MQTT_PORT` / `MQTT_USERNAME` / `MQTT_PASSWORD`

### Build, Upload & Monitor a Node
```powershell
# Replace <node-folder> and <COM_PORT> (e.g., node-living-room, COM5)
pio run -d <node-folder> -t upload --upload-port <COM_PORT>
pio device monitor -p <COM_PORT> -b 115200
```

---

## Verification & Automated Checks

Run both static analysis across all four live firmware files and the universal native Unity suite with one command:

```powershell
.\run_checks.ps1
```

### Static Code Analysis (`cppcheck`)
* **Universal standalone scan (`reports/cppcheck_all_nodes.txt`):** `6/6` C files checked to **100%** (`node-bathroom/src/main.c`, `node-bedroom/src/main.c`, `node-kitchen/src/main.c`, `node-living-room/src/main.c`, `unit_tests/lib/smart_home_logic/smart_home_logic.c`, `unit_tests/test/test_all_nodes/test_all_nodes.c`) — **0 errors, 0 warnings**.
* **PlatformIO `pio check` (`node-living-room`):** `PASSED` in `0.30s` (`0 HIGH`, `0 MEDIUM`, `1 LOW` non-blocking style hint: `constVariablePointer` on `event` at `src/main.c:207`).

### Unit Testing (`Unity@2.6.1`, `native` Environment)
* **Result (`reports/unit_test_all_nodes.txt`):** **`6 test cases: 6 succeeded`** in `00:00:08.208` (`PASSED`)

| Test Case | Coverage | Status |
| :--- | :--- | :---: |
| `test_parse_curtain_command_valid` | Accepts exact `OPEN_CURTAINS` and `CLOSE_CURTAINS` payloads | `PASSED` |
| `test_parse_curtain_command_invalid` | Rejects malformed, lowercase, trailing, empty, and `NULL` inputs | `PASSED` |
| `test_curtain_angle_to_pulse_us` | Maps `0°–180°` to `500–2400 µs` (`90°` → `1450 µs`) and clamps out-of-range inputs | `PASSED` |
| `test_build_influx_payload_all_rooms` | Validates exact Line Protocol for `bathroom`, `bedroom`, `kitchen`, `living_room` | `PASSED` |
| `test_build_influx_payload_guards` | Guards against buffer truncation, empty room name, and `NULL` inputs | `PASSED` |
| `test_sensor_state_labels` | Maps binary PIR/LDR bits to human-readable status labels | `PASSED` |

---

## Demonstration & Evidence

* **Acceptance Test Report:** [`testing/`](./testing/)
* **Demo Video Link:** `<https://drive.google.com/file/d/15GfKIp4RUKH8GDxuY8d7yKcDxwUtM4fm/view?usp=sharing>`
* **Hardware Photos:** `<>`

---

## Security & Privacy

Never commit Wi-Fi passwords, Railway proxy URLs, MQTT usernames/passwords, or InfluxDB API tokens to a public repository. Local credential headers (`**/src/secrets.h`, `**/src/config.h`) and build caches (`.pio/`, `build/`, `managed_components/`) are excluded via `.gitignore`.

---

## System Limitations

1. **DHT11 Sensor Constraints:** DHT11 modules were used instead of DHT22, limiting measurement range (`0–50 °C`, `20–90% RH` nominal; software-guarded `0–60 °C`, `10–100% RH`) and resolution (`±2 °C`, `±5% RH`), with a minimum `2 s` polling interval.
2. **Binary Light Sensing (Digital LDR):** The LDR module is read as a digital input (`1` = Bright, `0` = Dark) based on its onboard potentiometer threshold rather than analog lux values.
3. **Unencrypted MQTT Transport:** Telemetry and commands use plain `mqtt://` over TCP with username/password authentication rather than TLS (`mqtts://`), which is suitable for a controlled academic prototype but not production deployment.
4. **Wi-Fi & Cloud Dependency:** Nodes require active Wi-Fi and internet access to reach the Railway-hosted Mosquitto broker; offline buffering/SD-card logging is not implemented.
5. **Prototype Actuator Scope:** The SG90 micro-servo demonstrates remote MQTT curtain actuation (`0°`–`90°`) with a 10-second auto-return and is not a high-torque or security-rated physical lock.

---

## Author & Course Details

* **Authors:**
  * Shyane Novelle R. Canayan
  * Miche Louie B. Acompañado
  * Emmery Mendoza
* **Program:** BS Computer Applications — Mindanao State University – Iligan Institute of Technology (MSU-IIT)
* **Course:** BCA152 – Microcontrollers
* **Instructor:** Asst. Prof. Paul Rodolf P. Castor, M.Sc.

---

## License

This project is licensed under the **MIT License** — see the [LICENSE](./LICENSE) file for details.
