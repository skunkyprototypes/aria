// =============================================================================
// secret.h — Polverine Sender board configuration
//
// INSTRUCTIONS FOR FIRST-TIME SETUP:
//   1. Copy this file and fill in all <PLACEHOLDER> values.
//   2. Never commit real credentials to source control.
// =============================================================================

// ─── Wi-Fi ────────────────────────────────────────────────────────────────────
#define WIFI_SSID        "YOUR_WIFI_SSID"       // <PLACEHOLDER>
#define WIFI_PASSWORD    "YOUR_WIFI_PASSWORD"   // <PLACEHOLDER>

// ─── MQTT broker ──────────────────────────────────────────────────────────────
// Set MQTT_BROKER to the LAN IP of the Raspberry Pi running Mosquitto.
#define MQTT_BROKER    "192.168.1.x"            // <PLACEHOLDER> — e.g. 192.168.1.100
#define MQTT_USER      "polverine"              // <PLACEHOLDER> — must match mosquitto passwd
#define MQTT_PASSWORD  "CHANGE-ME-STRONG"              // <PLACEHOLDER>
#define MQTT_CLIENT_ID "polverine-01"
