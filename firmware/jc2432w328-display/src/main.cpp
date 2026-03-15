// =============================================================================
// CYD_Display.ino — Main firmware sketch for the ESP32 CYD display board
//
// Hardware:
//   • JC2432W328 ESP32 module
//   • ILI9341 2.8" 240×320 SPI TFT display
//     (MOSI=13, MISO=12, SCLK=14, CS=15, DC=2, RST=EN/tied, BL=GPIO27)
//
// Role in the Polverine system:
//   Subscribes to MQTT topics published by the Polverine ESP32-S3 sender and
//   renders live air quality data using LVGL v8 widgets on the TFT display.
//   No data is published; this board is a subscriber/display only.
//
// MQTT topics subscribed (canonical — must match sender firmware exactly):
//   polverine/sensors/pm   (QoS 1) — pm1, pm2_5, pm10, timestamp
//   polverine/sensors/env  (QoS 1) — temperature, humidity, pressure, voc, timestamp
//   polverine/alerts/pm    (QoS 0) — level, message, threshold, value, pollutant
//
// Libraries (see platformio.ini for pinned versions):
//   • LovyanGFX  1.1.x  — ILI9341 hardware driver (LVGL backend)
//   • LVGL       8.3.x  — widget toolkit (NOT v9)
//   • PubSubClient 2.8.0 — MQTT client
//   • ArduinoJson  7.x  — JSON deserialisation (JsonDocument API)
//   • WiFi, esp_timer   — bundled with Arduino ESP32 core 3.x (IDF v5.5)
//
// Execution model:
//   lv_timer_handler() and client.loop() are called every iteration of loop().
//   LVGL's internal tick is driven by a 5 ms esp_timer ISR (lv_tick_inc).
//   WiFi and MQTT reconnects are handled in loop() with non-blocking checks.
// =============================================================================

#include <Arduino.h>
#include <Wire.h>
#include <WiFi.h>
#include <esp_timer.h>

#include <ArduinoJson.h>     // v7 — JsonDocument
#include <PubSubClient.h>

// LovyanGFX must be included BEFORE lvgl.h so the LGFX class definition in
// display_config.h can reference lgfx:: types.
#include <LovyanGFX.hpp>
#include <lvgl.h>
#include <lv_api_map.h>

// Project headers — order matters: config.h first (pin/color constants),
// then lv_conf.h (already transitively included by lvgl.h via the build flag,
// but explicit inclusion ensures IDE navigation works), then the display
// driver, then the UI layer.
#include "config.h"
#include "lv_conf.h"
#include "display_config.h"
#include "ui_screens.h"

// =============================================================================
// ── Forward declarations ──────────────────────────────────────────────────────
// =============================================================================
void        mqttCallback(char *topic, byte *payload, unsigned int length);
void        mqttReconnect();
bool        wifiConnect();
void        getTimestamp(char *buf, size_t len);
static void lvgl_tick_cb(void *arg);

// =============================================================================
// ── Global objects ────────────────────────────────────────────────────────────
// =============================================================================

WiFiClient   wifiClient;
PubSubClient mqttClient(wifiClient);

// LVGL tick timer handle — created once in setup(), never deleted
static esp_timer_handle_t lvgl_tick_timer = nullptr;

// Tracks when the last successful MQTT message arrived (for stale-data UI)
static uint32_t lastMqttMsgMs = 0;

// Status timestamp buffer — updated on every MQTT message, shown in status bar
static char statusTimestamp[24] = "--:--:--";

// =============================================================================
// ── LVGL tick ISR ─────────────────────────────────────────────────────────────
// =============================================================================

/**
 * lvgl_tick_cb — esp_timer callback fired every LVGL_TICK_PERIOD_MS (5 ms).
 *
 * Calls lv_tick_inc() to advance LVGL's internal timebase.  This drives
 * animation timers, inactivity tracking, and the periodic refresh scheduler.
 *
 * Running this as a hardware timer callback (rather than calling it in loop())
 * ensures the tick increment is consistent even when lv_timer_handler() takes
 * longer than one tick period.
 *
 * @param arg  Unused user data pointer (required by esp_timer API).
 */
static void lvgl_tick_cb(void *arg) {
    (void)arg;
    lv_tick_inc(LVGL_TICK_PERIOD_MS);
}

// =============================================================================
// ── setup() ──────────────────────────────────────────────────────────────────
// =============================================================================

void setup() {
    // ── Serial ────────────────────────────────────────────────────────────────
    Serial.begin(115200);
    delay(300);   // Allow USB-CDC to enumerate
    Serial.println(F("\n=== Polverine CYD Display Firmware ==="));

    // ── Backlight PWM ─────────────────────────────────────────────────────────
    // Configure LEDC before display_init() so the backlight is on as soon as
    // LovyanGFX initialises the panel.
    // Note: ledcSetup / ledcAttachPin is the ESP32 Arduino Core 2.x API.
    // Arduino ESP32 Core 3.x introduced ledcAttach(); both compile on 3.x.
    ledcSetup(BL_LEDC_CHANNEL, BL_LEDC_FREQ_HZ, BL_LEDC_RESOLUTION);
    ledcAttachPin(TFT_BL, BL_LEDC_CHANNEL);
    ledcWrite(BL_LEDC_CHANNEL, BL_DUTY_DEFAULT);   // 200/255 ≈ 78% brightness
    Serial.println(F("[INFO] Backlight PWM configured"));

    // ── Display + LVGL initialisation ─────────────────────────────────────────
    // display_init() (defined in display_config.h) calls tft.init(), lv_init(),
    // registers the draw buffer, and registers the display driver.
    display_init();

    // ── LVGL tick timer ───────────────────────────────────────────────────────
    // Create a periodic esp_timer that calls lv_tick_inc(5) every 5 ms.
    // This is the recommended approach for Arduino ESP32 (avoids FreeRTOS task).
    esp_timer_create_args_t timer_args = {
        .callback        = lvgl_tick_cb,
        .arg             = nullptr,
        .dispatch_method = ESP_TIMER_TASK,
        .name            = "lvgl_tick",
        .skip_unhandled_events = true,
    };
    esp_err_t err = esp_timer_create(&timer_args, &lvgl_tick_timer);
    if (err != ESP_OK) {
        Serial.printf("[ERROR] esp_timer_create failed: %d\n", err);
    } else {
        // Period is in microseconds
        esp_timer_start_periodic(lvgl_tick_timer,
                                 (uint64_t)LVGL_TICK_PERIOD_MS * 1000ULL);
        Serial.printf("[INFO] LVGL tick timer started (%d ms period)\n",
                      LVGL_TICK_PERIOD_MS);
    }

    // ── Build LVGL widget tree ────────────────────────────────────────────────
    // ui_init() (defined in ui_screens.h) creates all widgets on lv_scr_act().
    ui_init();

    // Show initial "connecting" state on the status bar before WiFi comes up
    ui_update_status(false, false, statusTimestamp);
    lv_timer_handler();   // Force one render pass so the initial UI is visible

    // ── Wi-Fi connection ──────────────────────────────────────────────────────
    Serial.printf("[INFO] Connecting to WiFi: %s\n", WIFI_SSID);
    bool wifiOk = wifiConnect();
    if (!wifiOk) {
        Serial.println(F("[WARN] WiFi connection failed — will retry in loop()"));
        // Do not halt; the display is still useful for showing "No WiFi" state
    }
    ui_update_status(wifiOk, false, statusTimestamp);
    lv_timer_handler();

    // ── MQTT client setup ─────────────────────────────────────────────────────
    mqttClient.setServer(MQTT_BROKER, MQTT_PORT);
    mqttClient.setCallback(mqttCallback);
    // Increase PubSubClient's internal buffer to accommodate full sensor payloads.
    // This must match (or be smaller than) MQTT_MAX_PACKET_SIZE in platformio.ini.
    mqttClient.setBufferSize(JSON_BUFFER_SIZE);
    // Keep-alive: 30 s — broker will disconnect client if silent for 1.5× this time
    mqttClient.setKeepAlive(30);

    // ── Initial MQTT connection ───────────────────────────────────────────────
    if (wifiOk) {
        mqttReconnect();
    }

    Serial.println(F("[INFO] Setup complete — entering main loop"));
}

// =============================================================================
// ── loop() ───────────────────────────────────────────────────────────────────
// =============================================================================

void loop() {
    // ── LVGL task handler — MUST be called every iteration ───────────────────
    // lv_timer_handler() runs all pending LVGL timers (animations, screen
    // refreshes, event callbacks) and flushes dirty display regions via
    // my_disp_flush().  It must be called more frequently than LV_DISP_DEF_REFR_PERIOD
    // (30 ms) to avoid visible tearing.
    lv_timer_handler();

    // ── MQTT state machine ────────────────────────────────────────────────────
    // client.loop() processes incoming QoS handshakes, PINGREQ/PINGRESP keep-
    // alive, and dispatches received messages to mqttCallback().
    if (mqttClient.connected()) {
        mqttClient.loop();
    }

    // ── WiFi health check (non-blocking) ─────────────────────────────────────
    static uint32_t lastWifiCheckMs = 0;
    uint32_t nowMs = millis();
    bool wifiOk = (WiFi.status() == WL_CONNECTED);

    if (!wifiOk && (nowMs - lastWifiCheckMs >= 5000UL)) {
        lastWifiCheckMs = nowMs;
        Serial.println(F("[WARN] WiFi lost — attempting reconnect"));
        wifiOk = wifiConnect();
        if (!wifiOk) {
            Serial.println(F("[WARN] WiFi reconnect failed — will retry"));
        }
    }

    // ── MQTT health check (non-blocking) ─────────────────────────────────────
    static uint32_t lastMqttCheckMs = 0;
    bool mqttOk = mqttClient.connected();

    if (!mqttOk && wifiOk && (nowMs - lastMqttCheckMs >= 5000UL)) {
        lastMqttCheckMs = nowMs;
        mqttReconnect();
        mqttOk = mqttClient.connected();
    }

    // ── Status bar refresh (every second) ────────────────────────────────────
    // Update connectivity indicators and clock display without hammering LVGL.
    static uint32_t lastStatusRefreshMs = 0;
    if (nowMs - lastStatusRefreshMs >= 1000UL) {
        lastStatusRefreshMs = nowMs;
        ui_update_status(wifiOk, mqttOk, statusTimestamp);
    }

    // ── Small yield to prevent watchdog starvation ────────────────────────────
    // lv_timer_handler() and the MQTT keep-alive are both time-bounded;
    // a 2 ms delay ensures the FreeRTOS idle task gets CPU time.
    delay(2);
}

// =============================================================================
// ── MQTT callback ─────────────────────────────────────────────────────────────
// =============================================================================

/**
 * mqttCallback — Invoked by PubSubClient when a subscribed message arrives.
 *
 * Parses the JSON payload for each of the three subscribed topics and calls
 * the appropriate UI update function.  Null JSON fields (sensor failures
 * represented as JSON null by the sender firmware) are handled gracefully:
 * we check doc["field"].isNull() before reading, and pass a sentinel of -1.0f
 * so the UI renders "--" instead of a bogus number.
 *
 * @param topic    C-string of the received topic.
 * @param payload  Raw bytes of the payload (NOT null-terminated by PubSubClient).
 * @param length   Byte length of payload.
 */
void mqttCallback(char *topic, byte *payload, unsigned int length) {
    // Guard against zero-length or oversized payloads
    if (length == 0 || length >= JSON_BUFFER_SIZE) {
        Serial.printf("[WARN] mqttCallback: unexpected payload length %u on %s\n",
                      length, topic);
        return;
    }

    // PubSubClient payload is NOT null-terminated; copy to a local buffer
    char buf[JSON_BUFFER_SIZE];
    memcpy(buf, payload, length);
    buf[length] = '\0';

    Serial.printf("[MQTT] %s → %s\n", topic, buf);

    // ── Deserialise JSON ──────────────────────────────────────────────────────
    // ArduinoJson v7: JsonDocument is dynamically sized; no static size needed.
    JsonDocument doc;
    DeserializationError jerr = deserializeJson(doc, buf, length);
    if (jerr) {
        Serial.printf("[ERROR] JSON parse failed on %s: %s\n",
                      topic, jerr.c_str());
        return;
    }

    // Record message arrival time for stale-data detection
    lastMqttMsgMs = millis();

    // ── Route by topic ────────────────────────────────────────────────────────

    if (strcmp(topic, TOPIC_PM) == 0) {
        // ── polverine/sensors/pm ──────────────────────────────────────────────
        // Expected fields: pm1, pm2_5, pm10, timestamp
        // Any field may be JSON null if the BMV080 produced an invalid reading.

        float pm1   = doc["pm1"].isNull()   ? -1.0f : doc["pm1"].as<float>();
        float pm2_5 = doc["pm2_5"].isNull() ? -1.0f : doc["pm2_5"].as<float>();
        float pm10  = doc["pm10"].isNull()  ? -1.0f : doc["pm10"].as<float>();

        // Capture timestamp for status bar (if present and non-null)
        if (!doc["timestamp"].isNull()) {
            const char *ts = doc["timestamp"].as<const char *>();
            if (ts != nullptr) {
                strncpy(statusTimestamp, ts, sizeof(statusTimestamp) - 1);
                statusTimestamp[sizeof(statusTimestamp) - 1] = '\0';
            }
        }

        Serial.printf("[PM] pm1=%.1f pm2_5=%.1f pm10=%.1f\n", pm1, pm2_5, pm10);
        ui_update_pm(pm1, pm2_5, pm10);

    } else if (strcmp(topic, TOPIC_ENV) == 0) {
        // ── polverine/sensors/env ─────────────────────────────────────────────
        // Expected fields: temperature, humidity, pressure, voc, timestamp
        // Any field may be JSON null if the BME690 produced an invalid reading.

        float temp = doc["temperature"].isNull() ? -999.0f : doc["temperature"].as<float>();
        float hum  = doc["humidity"].isNull()    ? -1.0f   : doc["humidity"].as<float>();
        float pres = doc["pressure"].isNull()    ? -1.0f   : doc["pressure"].as<float>();
        float voc  = doc["voc"].isNull()         ? -1.0f   : doc["voc"].as<float>();

        // Update status timestamp if not already set from a PM message
        if (!doc["timestamp"].isNull()) {
            const char *ts = doc["timestamp"].as<const char *>();
            if (ts != nullptr) {
                strncpy(statusTimestamp, ts, sizeof(statusTimestamp) - 1);
                statusTimestamp[sizeof(statusTimestamp) - 1] = '\0';
            }
        }

        Serial.printf("[ENV] temp=%.2f hum=%.1f pres=%.1f voc=%.0f\n",
                      temp, hum, pres, voc);
        ui_update_env(temp, hum, pres, voc);

    } else if (strcmp(topic, TOPIC_ALERT) == 0) {
        // ── polverine/alerts/pm ───────────────────────────────────────────────
        // Expected fields: level, message, threshold, value, pollutant
        // Published by Node-RED when a PM threshold is exceeded.
        // QoS 0 — no acknowledgement required; missed alerts are non-critical.

        const char *level = doc["level"].isNull()   ? nullptr : doc["level"].as<const char *>();
        const char *msg   = doc["message"].isNull() ? nullptr : doc["message"].as<const char *>();

        // Log additional context fields for diagnostics (not displayed)
        if (!doc["pollutant"].isNull() && !doc["value"].isNull()) {
            Serial.printf("[ALERT] pollutant=%s value=%.1f threshold=%.1f\n",
                          doc["pollutant"].as<const char *>(),
                          doc["value"].as<float>(),
                          doc["threshold"].isNull() ? 0.0f : doc["threshold"].as<float>());
        }

        ui_show_alert(level, msg);

    } else {
        // Received a message on an unexpected topic — log and ignore
        Serial.printf("[WARN] Unexpected topic: %s\n", topic);
    }
}

// =============================================================================
// ── mqttReconnect() ──────────────────────────────────────────────────────────
// =============================================================================

/**
 * mqttReconnect — Attempt to connect to the MQTT broker up to
 *                 MQTT_MAX_RECONNECT_ATTEMPTS times.
 *
 * On each attempt:
 *   1. Connects with MQTT_CLIENT_ID, MQTT_USER, MQTT_PASSWORD.
 *   2. On success, subscribes to all three topics.
 *   3. On failure, waits 2 s × attempt_number before retrying.
 *
 * This is a blocking function for the duration of each attempt + delay.
 * It is intentionally blocking on first call (in setup()) and gated to run
 * only every 5 s in loop() to avoid stalling LVGL rendering.
 */
void mqttReconnect() {
    int attempts = 0;

    while (!mqttClient.connected() && attempts < MQTT_MAX_RECONNECT_ATTEMPTS) {
        attempts++;
        Serial.printf("[INFO] MQTT connect attempt %d/%d → %s:%d\n",
                      attempts, MQTT_MAX_RECONNECT_ATTEMPTS, MQTT_BROKER, MQTT_PORT);

        // Connect with client ID and credentials.
        // No LWT is registered on the display board — it is a subscriber only.
        bool ok = mqttClient.connect(MQTT_CLIENT_ID, MQTT_USER, MQTT_PASSWORD);

        if (ok) {
            Serial.println(F("[INFO] MQTT connected"));

            // Subscribe to PM sensor topic (QoS 1 — request at-least-once delivery)
            bool s1 = mqttClient.subscribe(TOPIC_PM,    1);
            // Subscribe to ENV sensor topic (QoS 1)
            bool s2 = mqttClient.subscribe(TOPIC_ENV,   1);
            // Subscribe to alert topic (QoS 0 — best-effort; alerts are non-critical)
            bool s3 = mqttClient.subscribe(TOPIC_ALERT, 0);

            Serial.printf("[INFO] Subscriptions: %s=%s  %s=%s  %s=%s\n",
                          TOPIC_PM,    s1 ? "OK" : "FAIL",
                          TOPIC_ENV,   s2 ? "OK" : "FAIL",
                          TOPIC_ALERT, s3 ? "OK" : "FAIL");

            if (!s1 || !s2 || !s3) {
                Serial.println(F("[WARN] One or more subscriptions failed — "
                                 "check broker ACL configuration"));
            }
            return;   // Success — exit early
        }

        // Connection failed — log state code and back off
        Serial.printf("[WARN] MQTT connect failed (state=%d) — retry in %d s\n",
                      mqttClient.state(), 2 * attempts);

        // Yield to LVGL during the back-off delay so the display stays responsive
        uint32_t backoff_ms = 2000UL * (uint32_t)attempts;
        uint32_t t0 = millis();
        while (millis() - t0 < backoff_ms) {
            lv_timer_handler();
            delay(10);
        }
    }

    if (!mqttClient.connected()) {
        Serial.println(F("[ERROR] MQTT reconnect exhausted all attempts — "
                         "will retry in loop()"));
    }
}

// =============================================================================
// ── wifiConnect() ────────────────────────────────────────────────────────────
// =============================================================================

/**
 * wifiConnect — Connect to the configured Wi-Fi network.
 *
 * Blocks for up to WIFI_CONNECT_TIMEOUT_MS milliseconds, calling
 * lv_timer_handler() while waiting so the display stays responsive.
 *
 * @return true if WL_CONNECTED before timeout, false otherwise.
 */
bool wifiConnect() {
    WiFi.mode(WIFI_STA);
    WiFi.begin(WIFI_SSID, WIFI_PASSWORD);

    uint32_t start = millis();
    while (WiFi.status() != WL_CONNECTED) {
        uint32_t elapsed = millis() - start;
        if (elapsed > WIFI_CONNECT_TIMEOUT_MS) {
            Serial.println(F("[ERROR] WiFi connection timed out"));
            return false;
        }
        // Service LVGL while waiting — keeps status bar animation smooth
        lv_timer_handler();
        delay(200);
        Serial.print('.');
    }

    Serial.printf("\n[INFO] WiFi connected — IP: %s  RSSI: %d dBm\n",
                  WiFi.localIP().toString().c_str(),
                  (int)WiFi.RSSI());
    return true;
}

// =============================================================================
// ── getTimestamp() ────────────────────────────────────────────────────────────
// =============================================================================

/**
 * getTimestamp — Write the current time as an ISO 8601 string.
 *
 * The CYD display board does not run NTP; it uses the timestamp embedded in
 * the last received MQTT message.  This function copies the cached timestamp
 * into the caller's buffer.
 *
 * If no MQTT message has been received yet, the string "1970-01-01T00:00:00Z"
 * is returned as a placeholder.
 *
 * @param buf  Destination buffer (caller-allocated).
 * @param len  Size of buf in bytes.
 */
void getTimestamp(char *buf, size_t len) {
    if (strlen(statusTimestamp) > 0 &&
        strcmp(statusTimestamp, "--:--:--") != 0) {
        strncpy(buf, statusTimestamp, len - 1);
        buf[len - 1] = '\0';
    } else {
        strncpy(buf, "1970-01-01T00:00:00Z", len - 1);
        buf[len - 1] = '\0';
    }
}
