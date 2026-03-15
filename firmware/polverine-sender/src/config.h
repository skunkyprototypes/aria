// =============================================================================
// config.h — Polverine Sender board configuration
//
// INSTRUCTIONS FOR FIRST-TIME SETUP:
//   1. Copy this file and fill in all <PLACEHOLDER> values.
//   2. Never commit real credentials to source control.
//      Add a .gitignore entry for a local override (e.g. config_local.h) if
//      you want to keep secrets out of version history.
// =============================================================================

#pragma once

// ─── Wi-Fi ────────────────────────────────────────────────────────────────────
#define WIFI_SSID        "YOUR_WIFI_SSID"       // <PLACEHOLDER>
#define WIFI_PASSWORD    "YOUR_WIFI_PASSWORD"   // <PLACEHOLDER>

// Wi-Fi connection timeout — give up and reboot after this many milliseconds
#define WIFI_CONNECT_TIMEOUT_MS  20000UL

// ─── MQTT broker ──────────────────────────────────────────────────────────────
// Set MQTT_BROKER to the LAN IP of the Raspberry Pi running Mosquitto.
#define MQTT_BROKER    "192.168.1.x"            // <PLACEHOLDER> — e.g. 192.168.1.100
#define MQTT_PORT      1883
#define MQTT_USER      "polverine"              // <PLACEHOLDER> — must match mosquitto passwd
#define MQTT_PASSWORD  "CHANGE-ME-STRONG"              // <PLACEHOLDER>
#define MQTT_CLIENT_ID "polverine-01"

// ─── Firmware metadata ────────────────────────────────────────────────────────
#define FIRMWARE_VERSION "1.0.0"

// ─── Publish intervals ────────────────────────────────────────────────────────
// Sensor readings (PM + ENV) are published every 10 s per system spec.
#define PUBLISH_INTERVAL_MS  10000UL

// Status heartbeat is published every 60 s.
#define STATUS_INTERVAL_MS   60000UL

// ─── MQTT topics (canonical — must match Architect Agent contract exactly) ────
#define TOPIC_PM     "polverine/sensors/pm"
#define TOPIC_ENV    "polverine/sensors/env"
#define TOPIC_STATUS "polverine/status"

// Last-will payload published by the broker when the device disconnects
// unexpectedly.  Keep it short — it must fit in the PubSubClient buffer.
#define MQTT_WILL_PAYLOAD "{\"status\":\"offline\"}"

// ─── NTP ──────────────────────────────────────────────────────────────────────
#define NTP_SERVER    "pool.ntp.org"
#define NTP_TIMEZONE  "UTC0"           // POSIX TZ string for UTC

// How long to wait for the first NTP sync before giving up (ms)
#define NTP_SYNC_TIMEOUT_MS  10000UL

// ─── JSON / MQTT buffer size ──────────────────────────────────────────────────
// Must match (or be smaller than) MQTT_MAX_PACKET_SIZE in platformio.ini.
#define JSON_BUFFER_SIZE 512

// ─── BMV080 SPI pin assignments ───────────────────────────────────────────────
// Per Polverine hardware schematic rev A.
#define BMV080_PIN_CS    10
#define BMV080_PIN_MOSI  11
#define BMV080_PIN_MISO  13
#define BMV080_PIN_SCK   12
#define BMV080_PIN_INT    5    // Active-low data-ready interrupt

// SPI clock — BMV080 datasheet supports up to 10 MHz; use 4 MHz for margin.
#define BMV080_SPI_FREQ_HZ  4000000UL

// ─── BME690 I2C pin assignments ───────────────────────────────────────────────
#define BME690_PIN_SDA  14
#define BME690_PIN_SCL  21

// BME690 I2C address: 0x76 (SDO → GND) or 0x77 (SDO → VDD).
// Adjust to match the PCB SDO pull resistor.
#define BME690_I2C_ADDR  0x76

// BME690
#define ERROR_DUR   600  //600ms panic led blinking
#define BME_SAMPLE_RATE BSEC_SAMPLE_RATE_LP   //BME690 sample rate

// ─── RGB LED pin assignments (active-LOW — drive LOW to illuminate) ───────────
#define LED_PIN_RED    47   // GPIO47 — Red channel
#define LED_PIN_GREEN  48   // GPIO48 — Green channel
#define LED_PIN_BLUE   38   // GPIO38 — Blue channel

// LED blink durations (ms)
#define LED_BLINK_SHORT_MS   200
#define LED_BLINK_LONG_MS    500
#define LED_BLINK_REPEAT     3    // Number of blinks on successful init

// ─── Watchdog ─────────────────────────────────────────────────────────────────
// Task WDT timeout in seconds.  Must be longer than the longest blocking call
// (NTP sync + sensor read + MQTT publish).
#define WDT_TIMEOUT_S  30

// ─── Sensor sanity limits (values outside these ranges are treated as errors) ──
#define PM_MAX_VALID_UG_M3     1000.0f
#define TEMP_MIN_VALID_C        -40.0f
#define TEMP_MAX_VALID_C        125.0f
#define HUMIDITY_MIN_VALID_PCT    0.0f
#define HUMIDITY_MAX_VALID_PCT  100.0f
#define PRESSURE_MIN_VALID_HPA    0.0f
#define PRESSURE_MAX_VALID_HPA 1200.0f

// Desired subscription list of BSEC3 outputs — see bsec3.h for the full list of available outputs
bsecSensor sensorList[] = {
        BSEC_OUTPUT_IAQ,
        BSEC_OUTPUT_RAW_TEMPERATURE,
        BSEC_OUTPUT_RAW_PRESSURE,
        BSEC_OUTPUT_RAW_HUMIDITY,
        BSEC_OUTPUT_RAW_GAS,
        BSEC_OUTPUT_STABILIZATION_STATUS,
        BSEC_OUTPUT_RUN_IN_STATUS,
        BSEC_OUTPUT_SENSOR_HEAT_COMPENSATED_TEMPERATURE,
        BSEC_OUTPUT_SENSOR_HEAT_COMPENSATED_HUMIDITY,
        BSEC_OUTPUT_STATIC_IAQ,
        BSEC_OUTPUT_CO2_EQUIVALENT,
        BSEC_OUTPUT_BREATH_VOC_EQUIVALENT,
        BSEC_OUTPUT_GAS_PERCENTAGE,
};
// Number of outputs in the subscription list
const uint8_t nSensorOutputs = sizeof(sensorList) / sizeof(sensorList[0]);
enum {
    IAQ_IDX = 0,
    IAQ_ACCURACY_IDX,
    RAW_TEMP_IDX,
    RAW_PRES_IDX,
    RAW_HUM_IDX,
    RAW_GAS_IDX,
    STAB_STATUS_IDX,
    RUN_IN_STATUS_IDX,
    COMP_TEMP_IDX,
    COMP_HUM_IDX,
    STATIC_IAQ_IDX,
    CO2_EQUIV_IDX,
    VOC_EQUIV_IDX,
    GAS_PERC_IDX,
    COMP_GAS_IDX
};
// Array to hold the latest BSEC output values, indexed by bsecSensor enum
float valuesList[] = {
        0.0f,   // IAQ
        0.0f,   // IAQ accuracy (not an actual sensor output, but useful to publish for debugging and visualization)
        0.0f,   // RAW_TEMPERATURE
        0.0f,   // RAW_PRESSURE
        0.0f,   // RAW_HUMIDITY
        0.0f,   // RAW_GAS
        0.0f,   // STABILIZATION_STATUS
        0.0f,   // RUN_IN_STATUS
        0.0f,   // SENSOR_HEAT_COMPENSATED_TEMPERATURE
        0.0f,   // SENSOR_HEAT_COMPENSATED_HUMIDITY
        0.0f,   // STATIC_IAQ
        0.0f,   // CO2_EQUIVALENT
        0.0f,   // BREATH_VOC_EQUIVALENT
        0.0f,   // GAS_PERCENTAGE
        0.0f    // Compensated gas resistance (not an actual BSEC output, but useful to publish for debugging and visualization)
};