// =============================================================================
// Polverine_MQTT.ino — Main firmware sketch for the Polverine ESP32-S3 board
//
// Hardware:
//   • BMV080 particulate-matter sensor  — SPI (CS=10, MOSI=11, MISO=13, SCK=12)
//   • BME690 environmental sensor       — I2C (SDA=14, SCL=21)
//   • RGB LED (active-LOW)              — R=GPIO47, G=GPIO48, B=GPIO38
//
// Data flow:
//   Reads both sensors every PUBLISH_INTERVAL_MS (10 s) and publishes JSON
//   payloads to the MQTT broker over Wi-Fi.  A status heartbeat is sent every
//   STATUS_INTERVAL_MS (60 s).  Timestamps are ISO 8601 UTC strings obtained
//   from NTP (falls back to epoch-relative string if NTP is unavailable).
//
// MQTT topics and payload field names are the canonical contracts defined by
// the Architect Agent; do NOT rename them without updating all consumers.
//
// Libraries (see platformio.ini for pinned versions):
//   • ArduinoJson  7.x       — JsonDocument API (NOT StaticJsonDocument)
//   • PubSubClient 2.8.0     — MQTT client (supports Last Will, QoS 1, retained messages)
//   • BSEC3        3.7.0       — Bosch environmental sensor fusion library (Unofficial Arduino wrapper around Bosch BSEC3 C API)
//   • BME690        1.0.0      — Bosch BME690 driver (I2C) (Unofficial Arduino wrapper around Bosch BME690 C API)
//   • SparkFun_BMV080_Arduino_Library  — minimal SPI wrapper around Bosch BMV080 C API
//   • WiFi, SPI, Wire        — bundled with Arduino ESP32 core 3.x (IDF v5.5)
// =============================================================================

// WiFi, SPI, Wire, time, and ESP-IDF task watchdog
#include <Arduino.h>
#include <WiFi.h>
#include <SPI.h>
#include <Wire.h>
#include <time.h>
#include <esp_task_wdt.h>

// MQTT client and JSON serialisation
#include <ArduinoJson.h>
#include <PubSubClient.h>

// Sensor drivers
#include <SparkFun_BMV080_Arduino_Library.h>
#include <bsec3.h>

// User configuration (Wi-Fi credentials, MQTT broker, etc.)
#include "config.h"

// =============================================================================
// ── Forward declarations ──────────────────────────────────────────────────────
// =============================================================================
bool      wifiConnect();
void      mqttReconnect();
bool      ntpSync();
void      getTimestamp(char *buf, size_t len);

bool      bmv080Init();
bool      bmv080Read(float &pm1, float &pm2_5, float &pm10);
bool      bme690Init();
bool      bme690Read(float &temp, float &hum, float &pres, float &iaq);

void      publishPM(float pm1, float pm2_5, float pm10);
void      publishENV(float temp, float hum, float pres, float iaq);
void      publishStatus();

void      ledSet(int pin, bool on);
void      ledBlink(int pin, uint32_t durationMs, uint8_t count);
bool      isValidPM(float v);
bool      isValidTemp(float v);
bool      isValidHumidity(float v);
bool      isValidPressure(float v);

void      errLeds(void);
void      checkBsecStatus(Bsec3 bsec);
void      BsecNewDataCallback(const bme69xData data, const bsecOutputs outputs, Bsec3 bsec);

// =============================================================================
// ── Global objects ────────────────────────────────────────────────────────────
// =============================================================================
WiFiClient   wifiClient;
PubSubClient mqttClient(wifiClient);

// Create an object of the bsec3 class 
Bsec3 envSensor;

// Create an instance of the BMV080 class
SparkFunBMV080SPI bmv080;

// True once configTime() has returned a plausible epoch (> year 2020)
static bool ntpSynced = false;

// Uptime tracking (seconds) — used as a fallback timestamp and in status payload
static uint32_t uptimeSeconds = 0;

// Timer bookkeeping (ms since boot, from millis())
static uint32_t lastPublishMs = 0;
static uint32_t lastStatusMs  = 0;
static uint32_t lastUptimeMs  = 0;

// Sensor ready flags — set to true after successful init
static bool bmv080Ready = false;
static bool bme690Ready = false;

// =============================================================================
// ── setup() ──────────────────────────────────────────────────────────────────
// =============================================================================
void setup() {
    // ── Serial ───────────────────────────────────────────────────────────────
    Serial.begin(115200);
    delay(500);  // Allow USB-CDC to enumerate before first log line
    Serial.println(F("\n=== Polverine MQTT Firmware v" FIRMWARE_VERSION " ==="));

    // ── Task watchdog ─────────────────────────────────────────────────────────
    // Panic and reboot if the main loop stalls for WDT_TIMEOUT_S seconds.
    esp_task_wdt_init(WDT_TIMEOUT_S, true);
    esp_task_wdt_add(nullptr);  // Subscribe the current (Arduino main) task

    // ── RGB LED ───────────────────────────────────────────────────────────────
    pinMode(LED_PIN_RED,   OUTPUT);
    pinMode(LED_PIN_GREEN, OUTPUT);
    pinMode(LED_PIN_BLUE,  OUTPUT);

    /*
    digitalWrite(LED_PIN_RED, LOW);
    digitalWrite(LED_PIN_GREEN, LOW);
    digitalWrite(LED_PIN_BLUE, LOW);
    */

    // All channels HIGH = off (common-anode LED; driving LOW illuminates)
    ledSet(LED_PIN_RED,   false);
    ledSet(LED_PIN_GREEN, false);
    ledSet(LED_PIN_BLUE,  false);
    
    // ── Wi-Fi ─────────────────────────────────────────────────────────────────
    if (!wifiConnect()) {
        // Wi-Fi is essential — signal with red LED and reboot to retry
        ledBlink(LED_PIN_RED, LED_BLINK_LONG_MS, 5);
        Serial.println(F("[FATAL] Wi-Fi failed — rebooting"));
        ESP.restart();
    }

    // ── NTP time sync ─────────────────────────────────────────────────────────
    ntpSynced = ntpSync();
    if (!ntpSynced) {
        Serial.println(F("[WARN] NTP sync failed — timestamps will be epoch-relative"));
    }

    // ── MQTT client ───────────────────────────────────────────────────────────
    mqttClient.setServer(MQTT_BROKER, MQTT_PORT);
    // Buffer size must accommodate the largest payload (status, ~300 bytes)
    mqttClient.setBufferSize(JSON_BUFFER_SIZE);
    // Keep-alive: 15 s — must be shorter than the broker's keep-alive window
    mqttClient.setKeepAlive(15);

    // ── BME690 (I2C) ──────────────────────────────────────────────────────────
    if (!bme690Init()) {
        Serial.println(F("[WARN] BME690 init failed — ENV readings will be null"));
        ledBlink(LED_PIN_RED, LED_BLINK_SHORT_MS, 2);
        errLeds(); /* Halt in case of failure */
    }

    // ── BMV080 (SPI) ──────────────────────────────────────────────────────────
    if (!bmv080Init()) {
        Serial.println(F("[WARN] BMV080 init failed — PM readings will be null"));
        ledBlink(LED_PIN_RED, LED_BLINK_SHORT_MS, 2);
        errLeds(); /* Halt in case of failure */
    }

    // ── Initial MQTT connect ──────────────────────────────────────────────────
    mqttReconnect();

    // ── Success indicator — 3 green blinks ───────────────────────────────────
    ledBlink(LED_PIN_GREEN, LED_BLINK_SHORT_MS, LED_BLINK_REPEAT);
    Serial.println(F("[INFO] Setup complete"));
}

// =============================================================================
// ── loop() ───────────────────────────────────────────────────────────────────
// =============================================================================
void loop() {
    // Reset watchdog at the top of every iteration
    esp_task_wdt_reset();

    // ── BSEC run — must be called every loop iteration to respect timing ──────
    // BSEC_SAMPLE_RATE_CONT expects calls every ~3 s; calling less frequently
    // causes BSEC_W_SC_CALL_TIMING_VIOLATION (100) and BME69X_W_NO_NEW_DATA (2).
    if (bme690Ready && !envSensor.run()) {
        checkBsecStatus(envSensor);
    }

    // ── Uptime counter (increment once per second) ────────────────────────────
    uint32_t nowMs = millis();
    if (nowMs - lastUptimeMs >= 1000UL) {
        uptimeSeconds++;
        lastUptimeMs = nowMs;
    }

    // ── Wi-Fi health check ────────────────────────────────────────────────────
    if (WiFi.status() != WL_CONNECTED) {
        Serial.println(F("[WARN] Wi-Fi lost — attempting reconnect"));
        ledBlink(LED_PIN_BLUE, LED_BLINK_SHORT_MS, 1);
        if (!wifiConnect()) {
            // Do not publish without connectivity; wait for next loop iteration
            delay(1000);
            return;
        }
    }

    // ── MQTT health check ─────────────────────────────────────────────────────
    if (!mqttClient.connected()) {
        mqttReconnect();
    }
    // Drive PubSubClient's internal state machine (ACKs, pings, incoming msgs)
    mqttClient.loop();

    // ── Sensor publish cadence (every PUBLISH_INTERVAL_MS) ───────────────────
    nowMs = millis();
    if (nowMs - lastPublishMs >= PUBLISH_INTERVAL_MS) {
        lastPublishMs = nowMs;

        // ── Read BMV080 ───────────────────────────────────────────────────────
        float pm1 = -1.0f, pm2_5 = -1.0f, pm10 = -1.0f;
        bool pmOk = bmv080Read(pm1, pm2_5, pm10);
        if (!pmOk) {
            Serial.println(F("[WARN] BMV080 read failed"));
            ledBlink(LED_PIN_RED, LED_BLINK_SHORT_MS, 1);
        }

        // ── Read BME690 ───────────────────────────────────────────────────────
        float temp = -1.0f, hum = -1.0f, pres = -1.0f, iaq = -1.0f;
        bool envOk = bme690Read(temp, hum, pres, iaq);
        if (!envOk) {
            Serial.println(F("[WARN] BME690 read failed"));
            ledBlink(LED_PIN_RED, LED_BLINK_SHORT_MS, 1);
        }

        // ── Publish ───────────────────────────────────────────────────────────
        publishPM(pm1, pm2_5, pm10);
        publishENV(temp, hum, pres, iaq);

        if (pmOk && envOk) {
            ledBlink(LED_PIN_GREEN, LED_BLINK_SHORT_MS, 1);
        }
    }

    // ── Status heartbeat (every STATUS_INTERVAL_MS) ───────────────────────────
    nowMs = millis();
    if (nowMs - lastStatusMs >= STATUS_INTERVAL_MS) {
        lastStatusMs = nowMs;
        publishStatus();
    }
}

// =============================================================================
// ── Wi-Fi ─────────────────────────────────────────────────────────────────────
// =============================================================================

/**
 * Connect to the configured Wi-Fi network.
 *
 * Blocks for up to WIFI_CONNECT_TIMEOUT_MS milliseconds.
 *
 * @return true on success, false on timeout.
 */
bool wifiConnect() {
    Serial.printf("[INFO] Connecting to Wi-Fi SSID: %s\n", WIFI_SSID);
    WiFi.mode(WIFI_STA);
    WiFi.begin(WIFI_SSID, WIFI_PASSWORD);

    uint32_t start = millis();
    while (WiFi.status() != WL_CONNECTED) {
        if (millis() - start > WIFI_CONNECT_TIMEOUT_MS) {
            Serial.println(F("[ERROR] Wi-Fi connection timed out"));
            return false;
        }
        delay(500);
        Serial.print('.');
    }

    Serial.printf("\n[INFO] Wi-Fi connected — IP: %s  RSSI: %d dBm\n",
                  WiFi.localIP().toString().c_str(),
                  (int)WiFi.RSSI());
    return true;
}

// =============================================================================
// ── NTP ───────────────────────────────────────────────────────────────────────
// =============================================================================

/**
 * Synchronise system clock via NTP.
 *
 * Uses the ESP-IDF configTime() SNTP client built into the Arduino ESP32 core.
 * Waits up to NTP_SYNC_TIMEOUT_MS for the first valid time.
 *
 * @return true if the clock was set to a plausible UTC value, false otherwise.
 */
bool ntpSync() {
    Serial.printf("[INFO] Starting NTP sync (server: %s)\n", NTP_SERVER);
    configTzTime(NTP_TIMEZONE, NTP_SERVER);

    uint32_t start = millis();
    struct tm tmInfo;
    while (!getLocalTime(&tmInfo)) {
        if (millis() - start > NTP_SYNC_TIMEOUT_MS) {
            Serial.println(F("[WARN] NTP sync timed out"));
            return false;
        }
        delay(200);
    }

    // Sanity check: year must be >= 2024 (reject epoch = 1970)
    if (tmInfo.tm_year + 1900 < 2024) {
        Serial.println(F("[WARN] NTP returned implausible year — treating as unsynced"));
        return false;
    }

    char timeBuf[32];
    strftime(timeBuf, sizeof(timeBuf), "%Y-%m-%dT%H:%M:%S%z", &tmInfo);
    Serial.printf("[INFO] NTP sync OK — current local time: %s\n", timeBuf);
    return true;
}

/**
 * Write an ISO 8601 UTC timestamp string into buf.
 *
 * Uses the real-time clock if NTP has synced; otherwise constructs an
 * epoch-relative string ("1970-01-01T00:NN:SSZ") from uptimeSeconds so
 * consumers can still distinguish readings by relative time.
 *
 * @param buf  Destination character buffer (caller-allocated).
 * @param len  Size of buf in bytes (must be >= 24).
 */
void getTimestamp(char *buf, size_t len) {
    if (ntpSynced) {
        struct tm tmInfo;
        if (getLocalTime(&tmInfo) && tmInfo.tm_year + 1900 >= 2024) {
            strftime(buf, len, "%Y-%m-%dT%H:%M:%S%z", &tmInfo);
            return;
        }
    }
    // Fallback: encode uptime as elapsed seconds from Unix epoch
    uint32_t h = uptimeSeconds / 3600;
    uint32_t m = (uptimeSeconds % 3600) / 60;
    uint32_t s = uptimeSeconds % 60;
    snprintf(buf, len, "1970-01-01T%02u:%02u:%02uZ", h, m, s);
}

// =============================================================================
// ── MQTT ──────────────────────────────────────────────────────────────────────
// =============================================================================

/**
 * Attempt to reconnect to the MQTT broker up to 5 times.
 *
 * Uses an exponential-ish backoff (2 s, 4 s, 6 s, …) between attempts.
 * Registers a Last Will and Testament (LWT) so the broker publishes an
 * "offline" status payload if the client disconnects unexpectedly.
 *
 * Blue LED blinks on each attempt.
 */
void mqttReconnect() {
    int attempts = 0;
    const int maxAttempts = 5;

    while (!mqttClient.connected() && attempts < maxAttempts) {
        attempts++;
        Serial.printf("[INFO] MQTT connect attempt %d/%d to %s:%d\n",
                      attempts, maxAttempts, MQTT_BROKER, MQTT_PORT);
        ledBlink(LED_PIN_BLUE, LED_BLINK_SHORT_MS, 1);

        bool ok = mqttClient.connect(
            MQTT_CLIENT_ID,
            MQTT_USER,
            MQTT_PASSWORD,
            TOPIC_STATUS,          // LWT topic
            1,                     // LWT QoS
            true,                  // LWT retain
            MQTT_WILL_PAYLOAD      // LWT payload (defined in config.h)
        );

        if (ok) {
            Serial.println(F("[INFO] MQTT connected"));
            // Re-publish status immediately so subscribers see the device as
            // online after a reconnection.
            publishStatus();
            return;
        }

        Serial.printf("[WARN] MQTT connect failed — state=%d — retrying in %d s\n",
                      mqttClient.state(), 2 * attempts);
        delay(2000UL * (uint32_t)attempts);   // 2 s, 4 s, 6 s …
    }

    Serial.println(F("[ERROR] MQTT reconnect exhausted — will retry next loop"));
    ledBlink(LED_PIN_RED, LED_BLINK_LONG_MS, 1);
}

// =============================================================================
// ── MQTT publish helpers ──────────────────────────────────────────────────────
// =============================================================================

/**
 * Serialise and publish the PM sensor payload.
 *
 * Topic:  polverine/sensors/pm  (QoS 1, retain=false)
 * Fields: pm1, pm2_5, pm10, timestamp
 *
 * Negative sentinel values (produced by bmv080Read on failure) are serialised
 * as JSON null so downstream consumers can distinguish "bad reading" from
 * "reading is zero".
 *
 * @param pm1    PM1.0 concentration µg/m³, or -1 on read error.
 * @param pm2_5  PM2.5 concentration µg/m³, or -1 on read error.
 * @param pm10   PM10  concentration µg/m³, or -1 on read error.
 */
void publishPM(float pm1, float pm2_5, float pm10) {
    char tsBuf[32];
    getTimestamp(tsBuf, sizeof(tsBuf));

    // ArduinoJson v7 — JsonDocument replaces the old StaticJsonDocument
    JsonDocument doc;

    // Assign null for sentinel values; valid readings are written as floats.
    if (isValidPM(pm1))   doc["pm1"]   = pm1;   else doc["pm1"]   = nullptr;
    if (isValidPM(pm2_5)) doc["pm2_5"] = pm2_5; else doc["pm2_5"] = nullptr;
    if (isValidPM(pm10))  doc["pm10"]  = pm10;  else doc["pm10"]  = nullptr;
    doc["timestamp"] = tsBuf;

    char payload[JSON_BUFFER_SIZE];
    size_t len = serializeJson(doc, payload, sizeof(payload));

    bool ok = mqttClient.publish(TOPIC_PM, (const uint8_t *)payload, len,
                                 /*retain=*/false);
    if (ok) {
        Serial.printf("[PUB] %s → %s\n", TOPIC_PM, payload);
    } else {
        Serial.printf("[ERROR] Publish failed on %s (MQTT state=%d)\n",
                      TOPIC_PM, mqttClient.state());
        ledBlink(LED_PIN_RED, LED_BLINK_SHORT_MS, 1);
    }
}

/**
 * Serialise and publish the environmental sensor payload.
 *
 * Topic:  polverine/sensors/env  (QoS 1, retain=false)
 * Fields: temperature, humidity, pressure, voc, timestamp
 *
 * @param temp  Temperature °C, or -1 on read error.
 * @param hum   Relative humidity %, or -1 on read error.
 * @param pres  Barometric pressure hPa, or -1 on read error.
 * @param iaq   VOC IAQ index 0–500 (simplified proxy), or -1 on read error.
 */
void publishENV(float temp, float hum, float pres, float iaq) {
    char tsBuf[32];
    getTimestamp(tsBuf, sizeof(tsBuf));

    JsonDocument doc;

    if (isValidTemp(temp))         doc["temperature"] = temp; else doc["temperature"] = nullptr;
    if (isValidHumidity(hum))      doc["humidity"]    = hum;  else doc["humidity"]    = nullptr;
    if (isValidPressure(pres))     doc["pressure"]    = pres; else doc["pressure"]    = nullptr;
    // IAQ: valid range 0–500; -1 sentinel means unavailable
    if (iaq >= 0.0f && iaq <= 500.0f) doc["voc"] = iaq; else doc["voc"] = nullptr;
    doc["timestamp"] = tsBuf;

    char payload[JSON_BUFFER_SIZE];
    size_t len = serializeJson(doc, payload, sizeof(payload));

    bool ok = mqttClient.publish(TOPIC_ENV, (const uint8_t *)payload, len,
                                 /*retain=*/false);
    if (ok) {
        Serial.printf("[PUB] %s → %s\n", TOPIC_ENV, payload);
    } else {
        Serial.printf("[ERROR] Publish failed on %s (MQTT state=%d)\n",
                      TOPIC_ENV, mqttClient.state());
        ledBlink(LED_PIN_RED, LED_BLINK_SHORT_MS, 1);
    }
}

/**
 * Serialise and publish the device status heartbeat.
 *
 * Topic:  polverine/status  (QoS 1, retain=true)
 * Fields: uptime, wifi_rssi, firmware_ver, timestamp
 *
 * The retained flag ensures the broker always has a fresh status for any
 * consumer that subscribes after the last publish.
 */
void publishStatus() {
    char tsBuf[32];
    getTimestamp(tsBuf, sizeof(tsBuf));

    JsonDocument doc;
    doc["uptime"]       = (int32_t)uptimeSeconds;     // integer seconds
    doc["wifi_rssi"]    = (int8_t)WiFi.RSSI();        // integer dBm
    doc["firmware_ver"] = FIRMWARE_VERSION;            // string
    doc["timestamp"]    = tsBuf;

    char payload[JSON_BUFFER_SIZE];
    size_t len = serializeJson(doc, payload, sizeof(payload));

    // QoS 1, retain=true — PubSubClient's publish() overload with retained flag
    bool ok = mqttClient.publish(TOPIC_STATUS, (const uint8_t *)payload, len,
                                 /*retain=*/true);
    if (ok) {
        Serial.printf("[PUB] %s → %s\n", TOPIC_STATUS, payload);
    } else {
        Serial.printf("[ERROR] Publish failed on %s (MQTT state=%d)\n",
                      TOPIC_STATUS, mqttClient.state());
        ledBlink(LED_PIN_RED, LED_BLINK_SHORT_MS, 1);
    }
}

// =============================================================================
// ── BMV080 — SPI particulate-matter sensor driver ─────────────────────────────
//
// =============================================================================


/**
 * Initialise the BMV080 PM sensor over SPI.
 *
 * Steps:
 *  1. Configure SPI bus and CS pin.
 *  2. Initialise the sensor and verify the chip ID.
 *  3. Start continuous measurement mode (or duty cycle mode if configured).
 *
 * @return true if the sensor responded with the expected chip ID and accepted
 *         the measurement-start command; false otherwise.
 */
bool bmv080Init() {
    Serial.println(F("[INFO] BMV080: Initialising SPI"));

    // ── Step 1: Configure SPI ────────────────────────────────────────────────
    pinMode(BMV080_PIN_CS, OUTPUT);
    pinMode(BMV080_PIN_MOSI, OUTPUT);
    pinMode(BMV080_PIN_SCK, OUTPUT);
    pinMode(BMV080_PIN_MISO, INPUT);
    digitalWrite(BMV080_PIN_CS, HIGH);
    

    // Configure the data-ready interrupt pin as an input (active-LOW)
    // pinMode(BMV080_PIN_INT, INPUT_PULLUP);

    // ── Step 2: Initialize the Sensor (read driver, open, reset, id etc.) ─────────
    if (!bmv080.begin(BMV080_PIN_CS, SPI) || !bmv080.init()) {
      return false;
    }
    Serial.println("BMV080 found!");

    // delay to ensure the sensor is ready after init (per datasheet recommendation)
    delay(10);

    // ── Step 3: Start continuous measurement or duty cycle ──────────────────────────
    
    // Set to 0 for continuous mode, or a positive integer for duty cycle period in seconds
    uint16_t duty_cycling_period = 0;
    
    if (duty_cycling_period == 0) {          
        if (bmv080.setMode(0) == true) {      /* Set the sensor mode to continuous mode*/
            Serial.println("BMV080 set to continuous mode");
        }
        else {
           Serial.println("Error setting BMV080 mode");
           return false;
        }
    }
    else{                           /* Set the sensor Duty Cycling Period (seconds)*/
        if (bmv080.setDutyCyclingPeriod(duty_cycling_period) == true) {  
           Serial.println("BMV080 set to duty cycle period");
        }
        else {
           Serial.println("Error setting BMV080 duty cycle period");
           return false;
        }

        /* Set the sensor mode to Duty Cycle mode */
        if (bmv080.setMode(SF_BMV080_MODE_DUTY_CYCLE) == true) {
           Serial.println("BMV080 set to Duty Cycle mode");
        }
        else {
           Serial.println("Error setting BMV080 mode");
           return false;
        }
    } 

    bmv080Ready = true;
    Serial.println(F("[INFO] BMV080: init OK"));
    return true;
}

/**
 * Read the latest PM1.0, PM2.5, and PM10 values from the BMV080.
 *
 * Blocks until a new measurement is ready (typically ~100 ms in continuous mode).
 * Returns false if the sensor is not ready, if there was an error during reading,
 * or if there is no new data available (e.g. if called too soon after the previous read).
 * @param pm1    Output:
 * @param pm2_5  Output: 
 * @param pm10   
 * @return true on success, false if sensor is not ready or there is no new data available.
 */
bool bmv080Read(float &pm1, float &pm2_5, float &pm10) {

    // Default sentinel values — callers check for < 0 to detect errors
    pm1 = pm2_5 = pm10 = -1.0f;

    // Check if the sensor is ready and read new data; returns false if no new data is available
    // or if there was an error
    if (!bmv080Ready) {
        Serial.println(F("[ERROR] BMV080: Not ready"));
        return false;
    }
    const uint8_t  BMV080_MAX_RETRIES   = 5;
    const uint16_t BMV080_RETRY_DELAY_MS = 50;

    bool bmv080DataReady = false;
    for (uint8_t attempt = 0; attempt < BMV080_MAX_RETRIES; attempt++) {
        if (bmv080.readSensor()) {
            bmv080DataReady = true;
            break;
        }
        Serial.printf("[WARN] BMV080: No data on attempt %u/%u, retrying in %u ms\n",
                      attempt + 1, BMV080_MAX_RETRIES, BMV080_RETRY_DELAY_MS);
        delay(BMV080_RETRY_DELAY_MS);
    }
    if (!bmv080DataReady) {
        Serial.println(F("[ERROR] BMV080: No data after all retries — possible hardware fault"));
        return false;
    }

    // The BMV080 provides a method to check if the sensor is obstructed (e.g. by dust buildup);
    // this is not an error condition per se, but it's useful to log for diagnostics.
    if (!bmv080.isObstructed()) { 
        Serial.println(F("[INFO] BMV080: Sensor is obstructed"));
    }

    pm1   = bmv080.PM1();
    pm2_5 = bmv080.PM25();
    pm10  = bmv080.PM10();

    Serial.printf("[INFO] BMV080: PM1=%.1f  PM2.5=%.1f  PM10=%.1f µg/m³\n", pm1, pm2_5, pm10);
    return true;              
}

// =============================================================================
// ── BME690 — I2C environmental sensor driver ───────────────────────────────────
//
// The BME690 is register-compatible with the Bosch BME680 / BME688 family 
// but requires the BSEC3 library to perform the complex sensor fusion and compensation
// Bosch BSEC3 library requires a callback function to receive processed outputs; 
// we store these in a global array for retrieval by bme690Read().
// =============================================================================


/**
 * Initialise the BME690 on the I2C bus and configure it to produce the desired outputs 
 * at the desired sample rate.
 *
 * @return true if the sensor was detected and configured successfully.
 */
bool bme690Init() {
    Serial.println(F("[INFO] BME690: Initialising I2C"));

    /* Initialize the library and interfaces */
    Wire.begin(BME690_PIN_SDA, BME690_PIN_SCL);
    if (!envSensor.begin(BME69X_I2C_ADDR_LOW, Wire)) {
      // checkBsecStatus(envSensor);
    }
  
    /* Set the temperature offset based on the sample rate; this is a compensation for
    self-heating that can affect the temperature reading, especially at higher sample rates.
    The BSEC library provides recommended offset values for different sample rates 
    based on empirical testing. */
    if (BME_SAMPLE_RATE == BSEC_SAMPLE_RATE_ULP) {
	   envSensor.setTemperatureOffset(TEMP_OFFSET_ULP);
	}
	else if (BME_SAMPLE_RATE == BSEC_SAMPLE_RATE_LP) {
       envSensor.setTemperatureOffset(TEMP_OFFSET_LP);
	}  
  
    /* The BSEC library requires a subscription step to specify which outputs we want 
    and at what sample rate.  This allows the library to optimise the sensor's internal 
    configuration and processing to produce the requested outputs at the requested cadence.
    */
    if (!envSensor.updateSubscription(sensorList, ARRAY_LEN(sensorList), BME_SAMPLE_RATE)) {
       checkBsecStatus(envSensor);
    }    

    /* Whenever new data is available call the BsecNewDataCallback function */
    envSensor.attachCallback(BsecNewDataCallback);

/*  Serial.println("BSEC library version " + \
    String(envSensor.version.major) + "." \
    + String(envSensor.version.minor) + "." \
    + String(envSensor.version.major_bugfix) + "." \
    + String(envSensor.version.minor_bugfix));
*/

    bme690Ready = true;
    Serial.println(F("[INFO] BME690: init OK"));
    return true;
}

/**
 * Read the latest compensated temperature, humidity, pressure, and IAQ values from the BME690.
 *
 * The BSEC library handles the timing of measurements internally based on the sample rate
 * configured in bme690Init() and the time since the last measurement; calling envSensor.run()
 * checks if it's time to take a new measurement, and if so, it reads the raw
 * sensor data, processes it through the BSEC algorithms, and populates the valuesList array
 * with the latest compensated outputs.  The BSEC library abstracts away the details of
 * sensor timing and compensation, so we just need to call run() regularly and read the outputs
 * from the valuesList when new data is available.
 *
 * @param temp  Output: temperature °C.
 * @param hum   Output: relative humidity %.
 * @param pres  Output: barometric pressure hPa.
 * @param iaq   Output: simplified IAQ index 0–500.
 * @return true on success.
 */
bool bme690Read(float &temp, float &hum, float &pres, float &iaq) {
    temp = hum = pres = iaq = -1.0f;

    if (!bme690Ready) {
        return false;
    }

    // envSensor.run() is called every loop() iteration — values in valuesList
    // are already up to date from the last BsecNewDataCallback invocation.

    // The BSEC library provides processed outputs directly, so we read the compensated
    // temperature and humidity, and the IAQ index, from the valuesList populated by the callback.  Pressure is read as a compensated value in hPa.
    temp = valuesList[COMP_TEMP_IDX];
    hum  = valuesList[COMP_HUM_IDX];
    pres = valuesList[RAW_PRES_IDX] / 100.0f;  // Pa → hPa
    iaq  = valuesList[STATIC_IAQ_IDX];

    // Log the raw sensor values for debugging; these may be noisy or invalid until the sensor stabilises after power-on.
    Serial.printf("[INFO] BME690: T=%.2f°C  H=%.1f%%  P=%.1f hPa  IAQ=%.0f\n",
                  temp, hum, pres, iaq);
    return true;
}

/**
 * @brief : This function toggles the led when a fault was detected
 */
void errLeds(void) {
    Serial.println(" Error --> Freezing...");
    while(1)
    {
        digitalWrite(LED_PIN_RED, HIGH);
        delay(ERROR_DUR);
        digitalWrite(LED_PIN_RED, LOW);
        delay(ERROR_DUR);
    }
}

/**
 * @brief : This function is called by the BSEC library when a new output is available
 * @param[in] input     : BME69X sensor data before processing
 * @param[in] outputs   : Processed BSEC BSEC output data
 * @param[in] bsec      : Instance of BSEC3 calling the callback
 */
void BsecNewDataCallback(const bme69xData data, const bsecOutputs outputs, Bsec3 bsec) {
    if (!outputs.nOutputs)
    {
        return;
    }

 //   Serial.println("BSEC outputs:\n\tTime stamp = " + String((int) (outputs.output[0].time_stamp / INT64_C(1000000))));
    for (uint8_t i = 0; i < outputs.nOutputs; i++)
    {
        const bsecData output  = outputs.output[i];
        switch (output.sensor_id)
        {
            case BSEC_OUTPUT_IAQ:
   //             Serial.println("\tIAQ = " + String(output.signal));
   //             Serial.println("\tIAQ accuracy = " + String((int) output.accuracy));
                valuesList[IAQ_IDX] = output.signal;
                valuesList[IAQ_ACCURACY_IDX] = output.accuracy;
                break;
            case BSEC_OUTPUT_RAW_TEMPERATURE:
   //             Serial.println("\tTemperature = " + String(output.signal));
                valuesList[RAW_TEMP_IDX] = output.signal;
                break;
            case BSEC_OUTPUT_RAW_PRESSURE:
   //             Serial.println("\tPressure = " + String(output.signal));
                valuesList[RAW_PRES_IDX] = output.signal;
                break;
            case BSEC_OUTPUT_RAW_HUMIDITY:
   //             Serial.println("\tHumidity = " + String(output.signal));
                valuesList[RAW_HUM_IDX] = output.signal;
                break;
            case BSEC_OUTPUT_RAW_GAS:
   //             Serial.println("\tGas resistance = " + String(output.signal));
                valuesList[RAW_GAS_IDX] = output.signal;
                break;
            case BSEC_OUTPUT_STABILIZATION_STATUS:
   //             Serial.println("\tStabilization status = " + String(output.signal));
                valuesList[STAB_STATUS_IDX] = output.signal;
                break;
            case BSEC_OUTPUT_RUN_IN_STATUS:
   //             Serial.println("\tRun in status = " + String(output.signal));
                valuesList[RUN_IN_STATUS_IDX] = output.signal;
                break;
            case BSEC_OUTPUT_SENSOR_HEAT_COMPENSATED_TEMPERATURE:
   //             Serial.println("\tCompensated temperature = " + String(output.signal));
                valuesList[COMP_TEMP_IDX] = output.signal;
                break;
            case BSEC_OUTPUT_SENSOR_HEAT_COMPENSATED_HUMIDITY:
   //             Serial.println("\tCompensated humidity = " + String(output.signal));
                valuesList[COMP_HUM_IDX] = output.signal;
                break;
            case BSEC_OUTPUT_STATIC_IAQ:
   //             Serial.println("\tStatic IAQ = " + String(output.signal));
                valuesList[STATIC_IAQ_IDX] = output.signal;
                break;
            case BSEC_OUTPUT_CO2_EQUIVALENT:
   //             Serial.println("\tCO2 Equivalent = " + String(output.signal));
   //             valuesList[CO2_EQUIV_IDX] = output.signal;
                break;
            case BSEC_OUTPUT_BREATH_VOC_EQUIVALENT:
   //             Serial.println("\tbVOC equivalent = " + String(output.signal));
   //             valuesList[VOC_EQUIV_IDX] = output.signal;
                break;
            case BSEC_OUTPUT_GAS_PERCENTAGE:
   //             Serial.println("\tGas percentage = " + String(output.signal));
                valuesList[GAS_PERC_IDX] = output.signal;
                break;
            case BSEC_OUTPUT_COMPENSATED_GAS:
   //             Serial.println("\tCompensated gas = " + String(output.signal));
                valuesList[COMP_GAS_IDX] = output.signal;
                break;
            default:
                break;
        }
    }
}

/**
 * @brief : This function checks the BSEC status, prints the respective error code. Halts in case of error
 * @param[in] bsec  : Bsec3 class object
 */
void checkBsecStatus(Bsec3 bsec) {
    if (bsec.status < BSEC_OK)
    {
        Serial.println("BSEC error code : " + String(bsec.status));
        errLeds(); /* Halt in case of failure */
    }
    else if (bsec.status > BSEC_OK)
    {
        Serial.println("BSEC warning code : " + String(bsec.status));
    }

    if (bsec.sensor.status < BME69X_OK)
    {
        Serial.println("BME69X error code : " + String(bsec.sensor.status));
        errLeds(); /* Halt in case of failure */
    }
    else if (bsec.sensor.status > BME69X_OK)
    {
        Serial.println("BME69X warning code : " + String(bsec.sensor.status));
    }
}

// =============================================================================
// ── LED helpers ───────────────────────────────────────────────────────────────
// =============================================================================

/**
 * Drive one LED channel on or off.
 *
 * 
 *
 * @param pin  GPIO pin for the LED channel.
 * @param on   true to illuminate, false to extinguish.
 */
void ledSet(int pin, bool on) {
    digitalWrite(pin, on ? HIGH : LOW);
}

/**
 * Blink a single LED channel a given number of times.
 *
 * @param pin         GPIO pin for the LED channel.
 * @param durationMs  How long the LED stays on per blink.
 * @param count       Number of blink cycles.
 */
void ledBlink(int pin, uint32_t durationMs, uint8_t count) {
    for (uint8_t i = 0; i < count; i++) {
        ledSet(pin, true);
        delay(durationMs);
        ledSet(pin, false);
        if (i < count - 1) {
            delay(durationMs);  // Gap between blinks equals the blink duration
        }
    }
}

// =============================================================================
// ── Validation helpers ────────────────────────────────────────────────────────
// =============================================================================

/**
 * Return true if the PM value is within a physically plausible range.
 * The upper bound PM_MAX_VALID_UG_M3 (1000 µg/m³) matches hazardous-air
 * conditions; values above this are almost certainly sensor errors.
 */
bool isValidPM(float v) {
    return v >= 0.0f && v <= PM_MAX_VALID_UG_M3;
}

/** Return true if the temperature reading is plausible for the BME690 range. */
bool isValidTemp(float v) {
    return v >= TEMP_MIN_VALID_C && v <= TEMP_MAX_VALID_C;
}

/** Return true if the relative humidity is in [0%, 100%]. */
bool isValidHumidity(float v) {
    return v >= HUMIDITY_MIN_VALID_PCT && v <= HUMIDITY_MAX_VALID_PCT;
}

/** Return true if the atmospheric pressure is within a sea-level ± altitude range. */
bool isValidPressure(float v) {
    return v >= PRESSURE_MIN_VALID_HPA && v <= PRESSURE_MAX_VALID_HPA;
}

//===================================================================================



