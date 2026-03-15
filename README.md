# aria
Air Quality Real-time IoT Analytics — An ESP32-S3 board (Polverine) reads PM2.5/PM10 and environmental data via Bosch BMV080/BME690 sensors, publishing over MQTT. A second ESP32 (CYD) displays live readings with an LVGL UI. Dockerized backend (Mosquitto → Node-RED → InfluxDB → Grafana) handles storage, alerting, and visualization wktn.
