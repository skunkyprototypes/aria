// =============================================================================
// secret.h — CYD Display board configuration
//
// INSTRUCTIONS FOR FIRST-TIME SETUP:
//   1. Fill in all <PLACEHOLDER> values before building.
//   2. Never commit real credentials to source control.
//      Add a .gitignore entry for a local override (e.g. config_local.h) if
//      you want to keep secrets out of version history.
//   3. MQTT_BROKER, MQTT_USER, and MQTT_PASSWORD must match the values used
//      by the Polverine sender firmware and the Mosquitto docker service.
// =============================================================================

// ─── Wi-Fi ────────────────────────────────────────────────────────────────────
#define WIFI_SSID        "YOUR_WIFI_SSID"       // <PLACEHOLDER>
#define WIFI_PASSWORD    "YOUR_WIFI_PASSWORD"   // <PLACEHOLDER>

// ─── MQTT broker ──────────────────────────────────────────────────────────────
// Set MQTT_BROKER to the LAN IP of the Raspberry Pi running Mosquitto.
// Must match the broker IP in the Polverine sender firmware config.h.
#define MQTT_BROKER    "192.168.1.x"            // <PLACEHOLDER> — e.g. 192.168.1.100
#define MQTT_USER      "cyd"              // <PLACEHOLDER> — must match mosquitto passwd
#define MQTT_PASSWORD  "changeme"              // <PLACEHOLDER>
