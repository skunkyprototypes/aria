#!/bin/sh
# =============================================================================
# Grafana entrypoint — auto-inject InfluxDB read-only token at startup
# =============================================================================
# Creates (or reuses) a scoped read-only InfluxDB token so Grafana's
# provisioned datasource works without manual gen-read-token.sh steps.
#
# Requires INFLUXDB_ADMIN_TOKEN in the environment (from .env via compose).
# Uses wget (Alpine — no curl) and grep/cut (no jq).
# On any error Grafana still starts; the datasource just won't connect.
# =============================================================================

MARKER_FILE="/var/lib/grafana/.influxdb_read_token"
INFLUX_BASE="${INFLUXDB_URL:-http://influxdb:8086}"
LOG_PREFIX="[entrypoint]"

# ── 1. If INFLUXDB_TOKEN is already provided, skip everything ───────────────
if [ -n "${INFLUXDB_TOKEN}" ]; then
    echo "${LOG_PREFIX} INFLUXDB_TOKEN already set via environment — skipping generation."
    exec /run.sh "$@"
fi

# ── 2. Need the admin token to proceed ──────────────────────────────────────
if [ -z "${INFLUXDB_ADMIN_TOKEN}" ]; then
    echo "${LOG_PREFIX} WARNING: INFLUXDB_ADMIN_TOKEN not set — cannot create read token."
    exec /run.sh "$@"
fi

# ── Helper: validate a token with a lightweight API call ────────────────────
validate_token() {
    _token="$1"
    # A simple /api/v2/buckets?limit=1 call; 200 = valid, anything else = invalid.
    _status=$(wget -q -O /dev/null -S \
        --header="Authorization: Token ${_token}" \
        "${INFLUX_BASE}/api/v2/buckets?limit=1" 2>&1 \
        | grep -m1 'HTTP/' | grep -o '[0-9][0-9][0-9]' | tail -1)
    [ "${_status}" = "200" ]
}

# ── 3. Try to reuse a cached token ─────────────────────────────────────────
if [ -f "${MARKER_FILE}" ]; then
    CACHED_TOKEN="$(cat "${MARKER_FILE}")"
    if [ -n "${CACHED_TOKEN}" ] && validate_token "${CACHED_TOKEN}"; then
        echo "${LOG_PREFIX} Reusing saved InfluxDB read token."
        export INFLUXDB_TOKEN="${CACHED_TOKEN}"
        exec /run.sh "$@"
    else
        echo "${LOG_PREFIX} Cached token invalid or expired — creating a new one."
        rm -f "${MARKER_FILE}"
    fi
fi

# ── 4. Wait for InfluxDB to be reachable (up to 30 s) ─────────────────────
echo "${LOG_PREFIX} Waiting for InfluxDB at ${INFLUX_BASE}..."
_waited=0
while [ "${_waited}" -lt 30 ]; do
    if wget -q -O /dev/null "${INFLUX_BASE}/health" 2>/dev/null; then
        break
    fi
    sleep 2
    _waited=$((_waited + 2))
done

if [ "${_waited}" -ge 30 ]; then
    echo "${LOG_PREFIX} WARNING: InfluxDB not reachable after 30 s — starting without read token."
    exec /run.sh "$@"
fi

# ── 5. Fetch org ID ────────────────────────────────────────────────────────
ORG_RESPONSE="$(wget -q -O - \
    --header="Authorization: Token ${INFLUXDB_ADMIN_TOKEN}" \
    "${INFLUX_BASE}/api/v2/orgs" 2>/dev/null)"

if [ -z "${ORG_RESPONSE}" ]; then
    echo "${LOG_PREFIX} WARNING: Could not fetch orgs — starting without read token."
    exec /run.sh "$@"
fi

# Extract first org id — JSON is {"orgs":[{"id":"<hex>", ...}]}
# Handle optional whitespace around the colon (e.g. "id": "..." or "id":"...")
ORG_ID="$(echo "${ORG_RESPONSE}" | grep -o '"id" *: *"[^"]*"' | head -1 | sed 's/"id" *: *"//;s/"//')"

if [ -z "${ORG_ID}" ]; then
    echo "${LOG_PREFIX} WARNING: Could not parse org ID — starting without read token."
    echo "${LOG_PREFIX} DEBUG: org response was: ${ORG_RESPONSE}"
    exec /run.sh "$@"
fi

# ── 6. Create scoped read-only token ──────────────────────────────────────
PAYLOAD="{\"orgID\":\"${ORG_ID}\",\"description\":\"grafana-read-only\",\"permissions\":[{\"action\":\"read\",\"resource\":{\"type\":\"buckets\"}}]}"

AUTH_RESPONSE="$(wget -q -O - \
    --header="Authorization: Token ${INFLUXDB_ADMIN_TOKEN}" \
    --header="Content-Type: application/json" \
    --post-data="${PAYLOAD}" \
    "${INFLUX_BASE}/api/v2/authorizations" 2>/dev/null)"

if [ -z "${AUTH_RESPONSE}" ]; then
    echo "${LOG_PREFIX} WARNING: Token creation request failed — starting without read token."
    exec /run.sh "$@"
fi

# Extract the token value from {"token":"<value>", ...}
NEW_TOKEN="$(echo "${AUTH_RESPONSE}" | grep -o '"token" *: *"[^"]*"' | head -1 | sed 's/"token" *: *"//;s/"//')"

if [ -z "${NEW_TOKEN}" ]; then
    echo "${LOG_PREFIX} WARNING: Could not parse new token — starting without read token."
    exec /run.sh "$@"
fi

# ── 7. Cache token and export ─────────────────────────────────────────────
echo "${NEW_TOKEN}" > "${MARKER_FILE}"
chmod 600 "${MARKER_FILE}"
echo "${LOG_PREFIX} InfluxDB read-only token created and saved."

export INFLUXDB_TOKEN="${NEW_TOKEN}"
exec /run.sh "$@"
