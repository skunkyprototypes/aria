# ARIA — AIR QUALITY REAL-TIME IOT ANALYTICS
## Architecture & Prompt Engineering Blueprint
### Version 1.1

| Sensor Node — Polverine (ESP32-S3) — BMV080 PM sensor + BME690 env sensor | Display Node — ESP32 CYD (JC2432W328) — ILI9341 2.8" TFT — LovyanGFX + LVGL v8 |
| --- | --- |
| Backend Stack — Mosquitto MQTT + Node-RED + InfluxDB v2 + Grafana (Docker Compose on 64-bit OS) | Agent Team — 7 specialized coding agents with a Coordinator, producing code, config, and docs |

## 1. System Architecture Overview

The ARIA project is a full-stack IoT monitoring solution. The Polverine environmental sensing board publishes sensor readings to an MQTT broker every 10 seconds. Two independent consumers subscribe: the ESP32 CYD display board shows a real-time dark-themed UI, and the Docker-hosted backend stack (Node-RED → InfluxDB → Grafana) records, transforms, alerts, and visualizes historical data. Air quality thresholds follow WHO 2021 guidelines.

### 1.1 Data Flow Diagram

| Layer | Component | Protocol / Interface | Data direction |
| --- | --- | --- | --- |
| Sensing | Polverine (ESP32-S3) | MQTT over Wi-Fi (TCP/IP) | → Broker |
| Broker | Mosquitto (Docker) | MQTT 3.1.1 | Fan-out to subscribers |
| Display | ESP32 CYD | MQTT subscribe | ← Broker |
| Ingest | Node-RED (Docker) | MQTT subscribe → transform | ← Broker → InfluxDB |
| Storage | InfluxDB v2 (Docker) | HTTP / Line Protocol | ← Node-RED |
| Visualization | Grafana (Docker) | InfluxDB HTTP API | ← InfluxDB → Browser |
| Alerting | Node-RED (Docker) | Evaluates thresholds | → Notification output |

### 1.2 MQTT Topic Schema

All topics are under the root namespace `aria/`. A single JSON payload per publish cycle is used for reliability and atomicity.

| Topic | Payload fields | Publisher | Subscribers |
| --- | --- | --- | --- |
| aria/sensors/pm | pm1, pm2_5, pm10, timestamp | Polverine | CYD, Node-RED |
| aria/sensors/env | temperature, humidity, pressure, voc, timestamp | Polverine | CYD, Node-RED |
| aria/status | uptime, wifi_rssi, firmware_ver | Polverine | Node-RED |
| aria/alerts/pm | level, message, threshold, value | Node-RED | Notification sink |

### 1.3 Publish Interval & Retention

| Parameter | Value |
| --- | --- |
| Publish interval | 10 seconds |
| InfluxDB retention policy | 365 days (1 year) |
| LVGL TFT refresh rate | Every 10 seconds (on MQTT message) |
| Grafana dashboard auto-refresh | 30 seconds (configurable) |

---

## 2. Coding Agent Team Design

Seven specialized coding agents collaborate under a Coordinator agent. Each agent receives a focused context, has clear input/output contracts, and hands off structured artifacts to the next agent. The Coordinator orchestrates sequencing and resolves conflicts between agent outputs.

### 2.1 Agent Team Map

| # | Agent Name | Primary Responsibility | Key Deliverable |
| --- | --- | --- | --- |
| 0 | Coordinator | Orchestrates all agents, tracks dependencies, resolves conflicts | Execution plan, integration checklist |
| 1 | Architect | System design, topic schema, data contracts, security model | Architecture spec (JSON schemas, topic map) |
| 2 | Polverine Firmware | Polverine Arduino firmware — MQTT publisher for PM + env data | Arduino .ino + libs + platformio.ini |
| 3 | CYD Display Firmware | ESP32 CYD firmware — LVGL v8 + LovyanGFX UI, MQTT subscriber | Arduino .ino + LVGL screens + pin config |
| 4 | Backend DevOps | Docker Compose stack — Mosquitto, Node-RED, InfluxDB, Grafana | docker-compose.yml + all config files |
| 5 | Node-RED Flow | MQTT→InfluxDB bridge, WHO 2021 threshold alerting, unit transforms | flows.json (importable) + env vars |
| 6 | Grafana Dashboard | Provisioned dashboards auto-loaded on container start | dashboard.json + datasource.yaml |

### 2.2 Agent Execution Sequence

Agents execute in dependency order. Some agents can work in parallel once their shared dependency (Agent 1 Architect) completes.

**Execution Order:** Agent 0 (Coordinator) → Agent 1 (Architect) → [Agent 2 + Agent 4 in parallel] → [Agent 3 + Agent 5 in parallel] → Agent 6 (Grafana) → Agent 0 final integration check

### 2.3 Handoff Contracts

Each agent consumes a structured context bundle and produces a structured artifact bundle. Agents must not produce prose only — all deliverables must be machine-readable files (code, JSON, YAML) with inline comments.

---

## 3. Agent Profiles & Prompt Templates

### Agent 0: Coordinator Agent — Orchestration & Integration

| | |
| --- | --- |
| 📥 Inputs | User requirements (this document); Agent deliverables as they complete |
| 📤 Outputs | Execution plan with sequencing; Integration checklist; Final validation report |
| 🛠 Tools | File system access; Ability to invoke other agents; Diff/conflict resolution |

**🧠 Prompt Summary**

You are the Coordinator Agent for the ARIA project build. Your role is to maintain a shared execution plan, track which agents have completed their deliverables, and ensure handoff contracts are respected. When all agents complete, produce a final integration checklist that validates: (1) MQTT topic names match across firmware and Node-RED, (2) JSON payload fields match across publisher and all subscribers, (3) Docker service names and ports are consistent, (4) Grafana datasource UID matches InfluxDB config. Flag any mismatch and re-task the responsible agent with a corrective prompt.

---

### Agent 1: Architect Agent — System Design & Data Contracts

| | |
| --- | --- |
| 📥 Inputs | Board specs (Polverine README); CYD display specs; User requirements |
| 📤 Outputs | MQTT topic schema (JSON); Payload JSON schemas with field types/units; Port allocation map; Security recommendations |
| 🛠 Tools | JSON Schema validator; Network diagram generator |

**🧠 Prompt Summary**

You are the Architect Agent. Design the complete data contracts for the ARIA project. Produce: (1) MQTT topic map with QoS levels and retain flags for each topic, (2) JSON Schema for each payload (pm topic, env topic, status topic), (3) port allocation table for all Docker services, (4) a brief security checklist (Mosquitto ACL, MQTT credentials, InfluxDB token management). Output must be structured JSON/YAML files, not prose. All field names must use snake_case. Include a timestamp field (ISO 8601 string) in every payload. PM values are in µg/m³, temperature in °C, humidity in %, pressure in hPa, VOC as IAQ index.

---

### Agent 2: Polverine Firmware Agent — Arduino Firmware — MQTT Publisher

| | |
| --- | --- |
| 📥 Inputs | Architect Agent output (topic schema, payload schema); Polverine README (pin map, sensor interfaces); Bosch BMV080 + BME690 SDK API reference |
| 📤 Outputs | Polverine_MQTT.ino (main sketch); config.h (WiFi, MQTT credentials, topic strings); platformio.ini; README_firmware.md |
| 🛠 Tools | Arduino/C++ code generation; Library dependency resolver |

**🧠 Prompt Summary**

You are the Polverine Firmware Agent. Write production-quality Arduino firmware for the Polverine ESP32-S3 board. The firmware must: connect to Wi-Fi with reconnect logic, connect to MQTT broker (with reconnect on disconnect), read BMV080 via SPI (CS=10, MOSI=11, MISO=13, SCK=12, INT=5) every 10 seconds, read BME690 via I2C (SDA=14, SCL=21) every 10 seconds, publish two JSON payloads to aria/sensors/pm and aria/sensors/env with QoS 1, publish a status payload to aria/status every 60 seconds, blink the RGB LED green on successful publish (GPIO47=R, GPIO48=G, GPIO38=B), blink red on MQTT error. Use ArduinoJson v7 for serialization. Use PubSubClient for MQTT. All credentials must be in config.h. Include detailed inline comments. Handle sensor read errors gracefully — publish null for failed fields rather than crashing.

---

### Agent 3: CYD Display Firmware Agent — Arduino Firmware — LVGL v8 + LovyanGFX UI

| | |
| --- | --- |
| 📥 Inputs | Architect Agent output (topic schema, payload schema); CYD pin configuration; UI design spec (dark theme, mixed card+gauge layout) |
| 📤 Outputs | CYD_Display.ino; display_config.h (LovyanGFX + LVGL setup); ui_screens.h (LVGL widget layout); config.h (WiFi, MQTT); lv_conf.h |
| 🛠 Tools | Arduino/C++ code generation; LVGL v8 layout designer |

**🧠 Prompt Summary**

You are the CYD Display Firmware Agent. Write production-quality Arduino firmware for the ESP32 CYD board (JC2432W328, ILI9341 240x320). Use LovyanGFX as the LVGL v8 display driver. The UI must use a dark background (#0D1117) with a professional AQI monitor aesthetic. Layout: top status bar (WiFi icon, MQTT status, timestamp). Left column: three arc gauges for PM1, PM2.5, PM10 with WHO 2021 color coding (green/yellow/orange/red/purple/maroon). Right column: four cards for Temperature (°C), Humidity (%), Pressure (hPa), VOC (IAQ). Subscribe to both aria/sensors/pm and aria/sensors/env via MQTT and update the UI on each message. CYD SPI pins for display: MOSI=13, SCLK=14, CS=15, DC=2, RST=EN, BL=27, MISO=12. Use lv_timer_handler() in main loop. Backlight GPIO27 must be PWM controlled. Include LVGL tick timer via esp_timer. Credentials in config.h.

---

### Agent 4: Backend DevOps Agent — Docker Compose Stack

| | |
| --- | --- |
| 📥 Inputs | Architect Agent output (port map, service names); 64-bit OS constraints |
| 📤 Outputs | docker-compose.yml; mosquitto/mosquitto.conf + passwd file instructions; influxdb/influxdb.env; grafana/grafana.env; .env (top-level vars); setup.sh (first-run initialization); README_docker.md |
| 🛠 Tools | Docker Compose v3 YAML generator; Shell script generator |

**🧠 Prompt Summary**

You are the Backend DevOps Agent. Write a complete Docker Compose v3 stack for 64-bit OS. Services: (1) Mosquitto 2.x — with authentication enabled, persistence, websockets on port 9001, (2) InfluxDB v2 (latest arm64) — with pre-configured bucket 'aria', org 'skunkyprototypes', 1 year retention, API token via env var, (3) Node-RED (nodered/node-red:latest-minimal) — with volume mount for flows and environment variables for all credentials, (4) Grafana OSS latest — with provisioning volumes mounted for datasources and dashboards, anonymous access disabled. All sensitive values must use .env file substitution (never hardcoded). Include a setup.sh that: creates required directories, generates a random InfluxDB token, creates Mosquitto password file, and prints a summary of access URLs. Include healthchecks for all services. Use named volumes for data persistence. All services on a custom bridge network 'aria-net'.

---

### Agent 5: Node-RED Flow Agent — MQTT Bridge, Alerting & Data Transformation

| | |
| --- | --- |
| 📥 Inputs | Architect Agent output (topic schema, payload schema); WHO 2021 PM thresholds; InfluxDB v2 connection details from DevOps Agent |
| 📤 Outputs | flows.json (importable Node-RED flow); node-red-env.sh (environment variable template); WHO_thresholds.md (reference) |
| 🛠 Tools | Node-RED flow JSON generator; JavaScript function node writer |

**🧠 Prompt Summary**

You are the Node-RED Flow Agent. Create a complete importable flows.json for Node-RED. The flow must include: (1) MQTT-in nodes subscribing to aria/sensors/pm and aria/sensors/env with QoS 1, (2) JSON parse nodes, (3) function nodes to transform units (temperature validation, pressure to kPa option, VOC IAQ to label), (4) InfluxDB v2 out nodes writing to measurements 'pm_readings' and 'env_readings' with tags: sensor=polverine, location=default, (5) threshold evaluation function nodes using WHO 2021 guidelines: PM2.5 annual mean >15µg/m³ = moderate, >25 = unhealthy, >50 = very unhealthy, >75 = hazardous; PM10 >45 = moderate, >75 = unhealthy, >150 = very unhealthy, (6) alert output nodes that emit to aria/alerts/pm topic via MQTT-out with retain=false, (7) a debug tab showing all payloads. Use environment variables for all credentials (MQTT_HOST, MQTT_USER, MQTT_PASS, INFLUXDB_URL, INFLUXDB_TOKEN, INFLUXDB_ORG, INFLUXDB_BUCKET). Include tab grouping and color-coded node labels.

---

### Agent 6: Grafana Dashboard Agent — Provisioned Dashboards & Datasource

| | |
| --- | --- |
| 📥 Inputs | InfluxDB connection details; Measurement names and field names from Node-RED Agent; WHO 2021 thresholds |
| 📤 Outputs | provisioning/datasources/influxdb.yaml; provisioning/dashboards/dashboard.yaml; provisioning/dashboards/aria_overview.json; provisioning/dashboards/aria_pm_history.json |
| 🛠 Tools | Grafana dashboard JSON generator; Flux query writer |

**🧠 Prompt Summary**

You are the Grafana Dashboard Agent. Produce fully provisioned Grafana configuration files that auto-load when the container starts. Datasource: InfluxDB v2 using the Flux query language, URL from env var. Dashboards: (1) 'Aria Overview' — a 6-panel dark-themed dashboard with: PM2.5 and PM10 time series (last 6 hours, with WHO threshold annotation lines), current PM1/PM2.5/PM10 stat panels with color thresholds, temperature/humidity/pressure time series, VOC IAQ gauge panel. (2) 'PM History' — daily aggregated PM2.5 and PM10 bar chart for the last 30 days with WHO guideline reference lines. All dashboards use the dark theme, 30-second auto-refresh, Flux queries against measurements pm_readings and env_readings. Include proper field selectors and aggregation windows. Use UID-based datasource references. Dashboard folder: 'ARIA'.

---

## 4. Integration Checklist

The Coordinator Agent must verify all items below before marking the build complete. Each item must be validated by comparing the actual agent output files — not by assumption.

### 4.1 MQTT Contract Validation

| Check | Source A | Source B | Must match |
| --- | --- | --- | --- |
| PM topic name | Polverine firmware config.h | Node-RED MQTT-in node | aria/sensors/pm |
| ENV topic name | Polverine firmware config.h | CYD firmware config.h + Node-RED | aria/sensors/env |
| PM payload fields | Polverine ArduinoJson serializer | Node-RED function node + CYD parser | pm1, pm2_5, pm10, timestamp |
| ENV payload fields | Polverine ArduinoJson serializer | Node-RED function node + CYD parser | temperature, humidity, pressure, voc, timestamp |
| MQTT broker host | All firmware config.h files | docker-compose.yml service name | Host LAN IP or hostname |
| MQTT credentials | Firmware config.h | mosquitto passwd + Node-RED env | username/password match |

### 4.2 Docker Service Validation

| Service | Port | Volume | Health check |
| --- | --- | --- | --- |
| Mosquitto | 1883 (MQTT), 9001 (WS) | mosquitto_data, mosquitto_log | TCP connect to 1883 |
| InfluxDB v2 | 8086 | influxdb_data | HTTP GET /health → 200 |
| Node-RED | 1880 | nodered_data | HTTP GET / → 200 |
| Grafana | 3000 | grafana_data, provisioning/ | HTTP GET /api/health → 200 |

### 4.3 WHO 2021 PM Threshold Reference

| Pollutant | WHO AQG Level | Interim Target 1 | Interim Target 2 | Interim Target 3 | UI Color |
| --- | --- | --- | --- | --- | --- |
| PM2.5 (annual) | 5 µg/m³ | 35 µg/m³ | 25 µg/m³ | 15 µg/m³ | Green < 5 / Yellow < 15 / Orange < 25 / Red ≥ 25 |
| PM2.5 (24h) | 15 µg/m³ | 75 µg/m³ | 50 µg/m³ | 37.5 µg/m³ | Used for real-time display |
| PM10 (annual) | 15 µg/m³ | 70 µg/m³ | 50 µg/m³ | 30 µg/m³ | Green < 15 / Yellow < 30 / Orange < 50 / Red ≥ 50 |
| PM10 (24h) | 45 µg/m³ | 150 µg/m³ | 100 µg/m³ | 75 µg/m³ | Used for real-time display |

---

## 5. Implementation Guide for Developers

### 5.1 Repository Structure

Recommended monorepo layout for all agent deliverables:

```
aria-project/
├── firmware/
│   ├── polverine-sender/         # Agent 2 output
│   │   ├── Polverine_MQTT.ino
│   │   ├── config.h
│   │   └── platformio.ini
│   └── cyd-display/              # Agent 3 output
│       ├── CYD_Display.ino
│       ├── display_config.h
│       ├── ui_screens.h
│       └── config.h
├── docker/                       # Agent 4 output
│   ├── docker-compose.yml
│   ├── .env
│   ├── setup.sh
│   ├── mosquitto/
│   │   └── mosquitto.conf
│   ├── nodered/
│   │   └── flows.json            # Agent 5 output
│   └── grafana/
│       └── provisioning/         # Agent 6 output
│           ├── datasources/
│           └── dashboards/
└── docs/                         # This document + architecture diagrams
```

### 5.2 First-Time Setup Sequence

1. Clone the repo and `cd` into `docker/`
2. Run `bash setup.sh` — this creates directories, generates tokens, creates Mosquitto passwords
3. Edit `.env` with your host LAN IP and desired credentials
4. Run `docker compose up -d` and verify all 4 services are healthy
5. Import `flows.json` in Node-RED (`http://host-ip:1880`), deploy flow
6. Flash Polverine firmware via Arduino IDE — update `config.h` with credentials and broker IP
7. Flash CYD display firmware — update `config.h` with same credentials and broker IP
8. Open Grafana at `http://host-ip:3000` — dashboards should auto-appear in the ARIA folder

### 5.3 Key Library Versions (Pinned)

| Library / Tool | Version | Where used | Notes |
| --- | --- | --- | --- |
| Arduino ESP32 Core (Espressif) | 3.x (IDF v5.5) | Both firmware | Required by Polverine board package |
| ArduinoJson | 7.x | Polverine firmware | Breaking changes vs v6 |
| PubSubClient | 2.8.0 | Both firmware | MQTT client |
| LovyanGFX | 1.1.x | CYD firmware | Display driver |
| LVGL | 8.3.x | CYD firmware | UI framework (v8, not v9) |
| InfluxDB | 2.x (latest) | Docker |
| Node-RED | latest-minimal | Docker | Add node-red-contrib-influxdb |
| Grafana OSS | latest | Docker | Use grafana/grafana-oss image |
| Mosquitto | 2.x | Docker | eclipse-mosquitto:2 |

### 5.4 Security Notes

> ⚠️ **Production Security Recommendations**
>
> 1. Enable Mosquitto ACL (access control list) — restrict Polverine to publish only, CYD and Node-RED to subscribe only.
> 2. Use TLS/SSL for MQTT in production — add a self-signed cert via mosquitto.conf for internal networks.
> 3. InfluxDB API tokens — use separate read-only token for Grafana and read-write token for Node-RED.
> 4. Grafana — disable anonymous access, use strong admin password.
> 5. Never expose ports 1883, 8086 directly to the internet — use a reverse proxy (Nginx) with authentication if remote access is needed.

---

## 6. Sample Prompts to Invoke Each Agent

Use these prompts verbatim (or adapted) when running the coding agent team. Each prompt is self-contained with all required context.

### 6.1 Invoking Agent 1 — Architect

> You are the Architect Agent for the ARIA project. Using the hardware specs below, produce the complete data contracts as structured JSON/YAML files. Hardware: Polverine ESP32-S3 with BMV080 (PM) and BME690 (env) sensors, publishing every 10 seconds. Consumers: ESP32 CYD display + Node-RED→InfluxDB backend. Output: (1) MQTT topic schema JSON, (2) JSON Schema for pm payload, (3) JSON Schema for env payload, (4) port allocation YAML, (5) security checklist markdown. Use snake_case field names. Include timestamp (ISO 8601) in every payload. PM in µg/m³, temp in °C, humidity in %, pressure in hPa, VOC as IAQ index 0-500.

### 6.2 Invoking Agent 2 — Polverine Firmware

> You are the Polverine Firmware Agent. Using the attached architecture spec [attach Agent 1 output], write the complete Arduino firmware for the Polverine ESP32-S3. Requirements: Wi-Fi + MQTT with auto-reconnect, BMV080 read via SPI (CS=10, MOSI=11, MISO=13, SCK=12, INT=5), BME690 read via I2C (SDA=14, SCL=21), publish to aria/sensors/pm and aria/sensors/env every 10s using ArduinoJson v7, QoS 1. RGB LED: green blink on success (GPIO48), red on error (GPIO47). Status heartbeat to aria/status every 60s. Credentials externalized to config.h. Handle sensor read failures by publishing null fields.

### 6.3 Invoking Agent 3 — CYD Display Firmware

> You are the CYD Display Firmware Agent. Using the attached architecture spec [attach Agent 1 output], write the complete Arduino firmware for the ESP32 CYD board (JC2432W328 / ILI9341 240x320). Use LovyanGFX as LVGL v8 backend driver. SPI pins: MOSI=13, SCLK=14, CS=15, DC=2, RST=EN, BL=27, MISO=12. Dark UI (#0D1117 background): top status bar, left column with 3 arc gauges for PM1/PM2.5/PM10 colored by WHO 2021 thresholds, right column with 4 metric cards (Temp/Humidity/Pressure/VOC). Subscribe to aria/sensors/pm and aria/sensors/env via PubSubClient. Update UI on every MQTT message received. PWM backlight on GPIO27.

### 6.4 Invoking Agent 4 — Backend DevOps

> You are the Backend DevOps Agent. Write a complete Docker Compose v3 stack for 64-bi OS. Services: Mosquitto 2.x (ports 1883+9001, authentication, persistence), InfluxDB v2 arm64 (port 8086, bucket=aria, org=skunkyprototypes, 1-year retention), Node-RED latest-minimal (port 1880, volume for flows), Grafana OSS (port 3000, provisioning volumes mounted). All secrets via .env substitution. Custom bridge network aria-net. Healthchecks on all services. Named volumes for data. Include setup.sh for first-run initialization (create dirs, generate InfluxDB token, create Mosquitto passwd, print access URLs).

### 6.5 Invoking Agent 5 — Node-RED Flow

> You are the Node-RED Flow Agent. Produce a complete importable flows.json for Node-RED. Include: MQTT-in nodes for aria/sensors/pm and aria/sensors/env (QoS 1), JSON parse, unit transformation function nodes, InfluxDB v2 out nodes writing to measurements pm_readings and env_readings with tags sensor=polverine, WHO 2021 threshold evaluation function nodes (PM2.5 24h: >15 moderate, >50 unhealthy, >75 very unhealthy; PM10 24h: >45 moderate, >100 unhealthy, >150 very unhealthy), MQTT-out alert node publishing to aria/alerts/pm. All broker/DB credentials as environment variables. Color-coded nodes, tab grouping, debug nodes.

### 6.6 Invoking Agent 6 — Grafana Dashboard

> You are the Grafana Dashboard Agent. Produce fully provisioned Grafana configuration: (1) provisioning/datasources/influxdb.yaml pointing to InfluxDB v2 Flux API using env var INFLUXDB_URL and INFLUXDB_TOKEN, (2) provisioning/dashboards/dashboard.yaml referencing a folder named ARIA, (3) aria_overview.json — dark theme, 6 panels: PM2.5+PM10 time series with WHO threshold lines, PM stat panels with color thresholds, temp/humidity/pressure time series, VOC gauge, (4) aria_pm_history.json — 30-day daily bar chart. Flux queries against measurements pm_readings and env_readings, 30s auto-refresh.
