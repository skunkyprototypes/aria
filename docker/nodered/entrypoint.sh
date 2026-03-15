#!/bin/sh
# Generate flows_cred.json from environment variables injected by docker-compose.
# This replaces the hard-coded flows_cred.json so secrets live only in .env.

cat > /data/flows_cred.json <<EOF
{
    "config-mqtt-broker": {
        "user": "${MQTT_USER}",
        "password": "${MQTT_PASS}"
    },
    "config-influxdb": {
        "token": "${INFLUXDB_TOKEN}"
    }
}
EOF

# Install additional nodes (InfluxDB) if not already present
if [ ! -d /data/node_modules/node-red-contrib-influxdb ]; then
  cd /data && npm install --unsafe-perm --no-update-notifier node-red-contrib-influxdb
fi

# Hand off to the official Node-RED entrypoint
exec /usr/src/node-red/entrypoint.sh "$@"
