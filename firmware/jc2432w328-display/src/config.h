// =============================================================================
// config.h — CYD Display board configuration
//
// INSTRUCTIONS FOR FIRST-TIME SETUP:
//   1. Fill in all <PLACEHOLDER> values before building.
//   2. Never commit real credentials to source control.
//      Add a .gitignore entry for a local override (e.g. config_local.h) if
//      you want to keep secrets out of version history.
//   3. MQTT_BROKER, MQTT_USER, and MQTT_PASSWORD must match the values used
//      by the Polverine sender firmware and the Mosquitto docker service.
// =============================================================================

#pragma once

#include <lvgl.h>   // Required for lv_color_hex() in the color constants below

// ─── Wi-Fi ────────────────────────────────────────────────────────────────────
#define WIFI_SSID        "YOUR_WIFI_SSID"       // <PLACEHOLDER>
#define WIFI_PASSWORD    "YOUR_WIFI_PASSWORD"   // <PLACEHOLDER>

// Wi-Fi connection timeout — give up and show error after this many milliseconds
#define WIFI_CONNECT_TIMEOUT_MS  20000UL

// ─── MQTT broker ──────────────────────────────────────────────────────────────
// Set MQTT_BROKER to the LAN IP of the Raspberry Pi running Mosquitto.
// Must match the broker IP in the Polverine sender firmware config.h.
#define MQTT_BROKER    "192.168.1.x"            // <PLACEHOLDER> — e.g. 192.168.1.100
#define MQTT_PORT      1883
#define MQTT_USER      "cyd"              // <PLACEHOLDER> — must match mosquitto passwd
#define MQTT_PASSWORD  "changeme"              // <PLACEHOLDER>
#define MQTT_CLIENT_ID "cyd-display-01"         // Unique client ID on the broker

// ─── MQTT topics (canonical — must match Architect Agent contract exactly) ────
// The CYD display is a subscriber only — it never publishes to these topics.
#define TOPIC_PM    "polverine/sensors/pm"      // QoS 1 — PM1, PM2.5, PM10
#define TOPIC_ENV   "polverine/sensors/env"     // QoS 1 — temperature, humidity, pressure, voc
#define TOPIC_ALERT "polverine/alerts/pm"       // QoS 0 — alert level, message, threshold, value

// ─── Display pin assignments (JC2432W328 / ILI9341) ──────────────────────────
// Per hardware schematic for the CYD board.  These map to the VSPI bus.
#define TFT_MOSI   13   // SPI MOSI
#define TFT_MISO   12   // SPI MISO (not used for write-only ILI9341 ops, but wired)
#define TFT_SCLK   14   // SPI Clock
#define TFT_CS     15   // Chip Select (active-LOW)
#define TFT_DC      2   // Data/Command select
#define TFT_RST    -1   // Reset — tied to EN line; pass -1 to skip software reset
#define TFT_BL     27   // Backlight PWM (LEDC channel 0)

// ─── Backlight PWM ────────────────────────────────────────────────────────────
#define BL_LEDC_CHANNEL   0       // LEDC channel for backlight
#define BL_LEDC_FREQ_HZ   5000    // PWM frequency in Hz
#define BL_LEDC_RESOLUTION 8      // 8-bit resolution: duty cycle 0–255
#define BL_DUTY_DEFAULT   200     // Default brightness (0=off, 255=max)

// ─── LVGL timing ──────────────────────────────────────────────────────────────
// Period of the esp_timer that calls lv_tick_inc().  Must be <= 10 ms.
#define LVGL_TICK_PERIOD_MS  5

// ─── JSON / MQTT buffer ───────────────────────────────────────────────────────
// Must match (or be smaller than) MQTT_MAX_PACKET_SIZE in platformio.ini.
#define JSON_BUFFER_SIZE  512

// ─── Alert overlay display duration (ms) ─────────────────────────────────────
// How long the alert banner remains visible before auto-dismissing.
#define ALERT_DISPLAY_MS  5000UL

// ─── MQTT reconnect ───────────────────────────────────────────────────────────
#define MQTT_MAX_RECONNECT_ATTEMPTS  5

// ─── WHO 2021 PM threshold color constants ────────────────────────────────────
// These LVGL color values drive arc gauge and card coloring at runtime.
// The macros use lv_color_hex() which is available after lvgl.h is included.
//
//   Good (green):              PM2.5 < 15, PM10 < 45, PM1 < 10
//   Moderate (yellow):         PM2.5 15–25, PM10 45–75, PM1 10–20
//   Unhealthy sensitive (orange): PM2.5 25–50, PM10 75–150, PM1 20–40
//   Hazardous (red):           PM2.5 >= 50, PM10 >= 150, PM1 >= 40
//
// Color values chosen for high contrast on the dark (#0D1117) background.
#define COLOR_GOOD     lv_color_hex(0x00C853)   // Green  — WHO Good
#define COLOR_MOD      lv_color_hex(0xFFD600)   // Yellow — WHO Moderate
#define COLOR_UNHLTHY  lv_color_hex(0xFF6D00)   // Orange — WHO Unhealthy (sensitive groups)
#define COLOR_HAZARD   lv_color_hex(0xD50000)   // Red    — WHO Hazardous

// ─── UI background and text colors ───────────────────────────────────────────
#define BG_COLOR       lv_color_hex(0x0D1117)   // Near-black background (GitHub dark)
#define TEXT_PRIMARY   lv_color_hex(0xE6EDF3)   // Off-white primary text
#define TEXT_SECONDARY lv_color_hex(0x8B949E)   // Gray secondary / label text
#define CARD_BG_COLOR  lv_color_hex(0x161B22)   // Slightly lighter card background
