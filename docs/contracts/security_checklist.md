# Polverine Security Checklist

## Mosquitto ACL

- [ ] Create `/mosquitto/config/acl` with per-user topic restrictions
- [ ] Polverine device user: write-only to `polverine/sensors/#` and `polverine/status`
- [ ] Node-RED user: read access to `polverine/sensors/#` and `polverine/status`; write access to `polverine/alerts/#`
- [ ] CYD display user: read-only to `polverine/sensors/#`, `polverine/status`, and `polverine/alerts/#`
- [ ] Grafana / InfluxDB read user: no MQTT access (InfluxDB auth used instead)
- [ ] Deny all wildcard `#` access by default (deny-by-default ACL policy)
- [ ] Set `acl_file /mosquitto/config/acl` in `mosquitto.conf`

## MQTT Authentication

- [ ] Enable password authentication: `password_file /mosquitto/config/passwd`
- [ ] Set `allow_anonymous false` in `mosquitto.conf`
- [ ] Create separate Mosquitto credentials for each client role: `polverine_device`, `nodered`, `cyd_display`
- [ ] Store credentials via `mosquitto_passwd -c /mosquitto/config/passwd <user>`
- [ ] Never hardcode credentials in firmware source; use `config.h` excluded from version control
- [ ] Rotate credentials after initial setup and store in `.env` only

## InfluxDB Token Scoping

- [ ] Create a **read-write token** for Node-RED: bucket `polverine`, org `blackiot` — write + read permissions
- [ ] Create a **read-only token** for Grafana: bucket `polverine`, org `blackiot` — read permission only
- [ ] Do not use the InfluxDB operator token in any application config
- [ ] Store tokens in `.env` under keys `INFLUXDB_TOKEN_NODERED` and `INFLUXDB_TOKEN_GRAFANA`
- [ ] Verify token scopes in InfluxDB UI at `http://<rpi-ip>:8086` under Load Data > API Tokens

## .env File Permissions

- [ ] Set file permissions: `chmod 600 docker/.env`
- [ ] Ensure `.env` is listed in `.gitignore` and never committed to version control
- [ ] Verify with `git status` that `.env` does not appear as a tracked file
- [ ] Use `.env.example` (with placeholder values only) as the committed reference template
- [ ] Restrict Docker compose directory ownership to the deploy user: `chown <user>:<user> docker/`

## TLS Recommendations

- [ ] Generate a self-signed CA and server certificate for Mosquitto (`mosquitto-tls` listener on port 8883)
- [ ] Update `mosquitto.conf` to add a TLS listener alongside the plain-text listener (or replace it in production)
- [ ] Update firmware `config.h` to use port 8883 and set `WiFiClientSecure` with the CA certificate
- [ ] Enable HTTPS for Node-RED editor behind a reverse proxy (e.g. nginx) with a valid TLS certificate
- [ ] Enable HTTPS for Grafana behind a reverse proxy; do not expose port 3000 to the public internet
- [ ] Consider Let's Encrypt certificates if the Raspberry Pi is reachable via a public domain name
- [ ] Disable unencrypted MQTT port 1883 once TLS is confirmed working on all clients
