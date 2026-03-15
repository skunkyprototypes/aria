#!/usr/bin/env bash
# =============================================================================
# ARIA — Air Quality Real-time IoT Analytics — Setup Script (safe to re-run)
# =============================================================================
# Run once before the first `docker compose up -d`, then re-run after the
# stack is up to auto-generate the scoped Grafana read token.
#
# What this script does:
#   1. Verifies docker and docker compose are available.
#   2. Creates required host-side bind-mount directories if needed.
#   3. Creates a .env file from a template if it doesn't exist, with placeholder values.
#   4. Generates a random 32-byte hex INFLUXDB_ADMIN_TOKEN and patches .env.
#   5. Sets secure permissions on .env (600).
#   6. Creates the Mosquitto passwd file using credentials from .env.
#   7. Creates mosquitto/acl if it does not already exist.
#   8. Prints a startup summary with service URLs and next steps.
#
#   Node-RED credentials are injected at runtime by entrypoint.sh.
# 
#   Grafana's custom entrypoint (grafana/entrypoint.sh) auto-generates a
#   scoped read-only token at container startup.
# =============================================================================

set -euo pipefail

# --------------- Colours for output -----------------------------------------
RED='\033[0;31m'
GREEN='\033[0;32m'
YELLOW='\033[1;33m'
CYAN='\033[0;36m'
BOLD='\033[1m'
RESET='\033[0m'

info()    { echo -e "${CYAN}[INFO]${RESET}  $*"; }
success() { echo -e "${GREEN}[OK]${RESET}    $*"; }
warn()    { echo -e "${YELLOW}[WARN]${RESET}  $*"; }
error()   { echo -e "${RED}[ERROR]${RESET} $*" >&2; }

# --------------- Resolve script directory -----------------------------------
SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"

# =============================================================================
# 1. Pre-flight checks
# =============================================================================
info "Checking dependencies..."

if ! command -v docker &>/dev/null; then
    error "docker is not installed or not in PATH. Install Docker Engine first."
    exit 1
fi
success "docker found: $(docker --version)"

# Support both `docker compose` (v2 plugin) and legacy `docker-compose`.
if docker compose version &>/dev/null 2>&1; then
    COMPOSE_CMD="docker compose"
elif command -v docker-compose &>/dev/null; then
    COMPOSE_CMD="docker-compose"
else
    error "Neither 'docker compose' (plugin) nor 'docker-compose' (v1) found."
    exit 1
fi
success "compose found: $($COMPOSE_CMD version)"

# =============================================================================
# 2. Create required bind-mount directories
# =============================================================================
info "Creating host directories..."

DIRS=(
    "${SCRIPT_DIR}/mosquitto"
    "${SCRIPT_DIR}/nodered"
    "${SCRIPT_DIR}/grafana/provisioning/datasources"
    "${SCRIPT_DIR}/grafana/provisioning/dashboards"
)

for dir in "${DIRS[@]}"; do
    if [[ ! -d "$dir" ]]; then
        mkdir -p "$dir"
        success "Created: $dir"
    else
        info "Already exists: $dir"
    fi
done

# =============================================================================
# 3. Initialise .env
# =============================================================================
ENV_FILE="${SCRIPT_DIR}/.env"

if [[ ! -f "$ENV_FILE" ]]; then
    warn ".env not found. Creating a template — fill in all CHANGE_ME values before starting."
    cat > "$ENV_FILE" <<'ENVTEMPLATE'
BROKER_HOST=192.168.1.x

MQTT_HOST=mosquitto

MQTT_POLVERINE_USER=polverine
MQTT_POLVERINE_PASS=CHANGE_ME_STRONG_PASS

MQTT_NODERED_USER=nodered
MQTT_NODERED_PASS=CHANGE_ME_STRONG_PASS

MQTT_CYD_USER=cyd
MQTT_CYD_PASS=CHANGE_ME_STRONG_PASS

INFLUXDB_ADMIN_USER=admin
INFLUXDB_ADMIN_PASSWORD=CHANGE_ME_STRONG_PASS
INFLUXDB_ADMIN_TOKEN=GENERATED_BY_SETUP

GRAFANA_ADMIN_USER=admin
GRAFANA_ADMIN_PASSWORD=CHANGE_ME_STRONG_PASS
ENVTEMPLATE
    success "Created .env template."
fi

# =============================================================================
# 4. Generate INFLUXDB_ADMIN_TOKEN and patch .env
# =============================================================================
info "Generating InfluxDB admin token..."

# Skip regeneration if a real token already exists in .env (idempotency guard).
NEW_INFLUXDB_ADMIN_TOKEN=""
if [[ -f "${SCRIPT_DIR}/.env" ]]; then
    EXISTING_TOKEN="$(grep -m1 '^INFLUXDB_ADMIN_TOKEN=' "${SCRIPT_DIR}/.env" | cut -d= -f2)"
    if [[ -n "$EXISTING_TOKEN" && "$EXISTING_TOKEN" != "GENERATED_BY_SETUP" && ${#EXISTING_TOKEN} -ge 32 ]]; then
        NEW_INFLUXDB_ADMIN_TOKEN="$EXISTING_TOKEN"
        success "Reusing existing INFLUXDB_ADMIN_TOKEN from .env (already set)."
    fi
fi

if [[ -z "$NEW_INFLUXDB_ADMIN_TOKEN" ]]; then
    if command -v openssl &>/dev/null; then
        NEW_INFLUXDB_ADMIN_TOKEN="$(openssl rand -hex 32)"
    elif [[ -r /dev/urandom ]]; then
        NEW_INFLUXDB_ADMIN_TOKEN="$(tr -dc 'a-f0-9' </dev/urandom | head -c 64)"
    else
        error "Cannot generate random token: openssl and /dev/urandom both unavailable."
        exit 1
    fi
    success "InfluxDB admin token generated (64 hex chars)."
fi

# Patch INFLUXDB_ADMIN_TOKEN in .env.
TMP_ENV="$(mktemp)"
sed "s|^INFLUXDB_ADMIN_TOKEN=.*|INFLUXDB_ADMIN_TOKEN=${NEW_INFLUXDB_ADMIN_TOKEN}|" \
    "$ENV_FILE" > "$TMP_ENV"
mv "$TMP_ENV" "$ENV_FILE"
success "INFLUXDB_ADMIN_TOKEN written to .env."

# =============================================================================
# 5. Set secure permissions on .env
# =============================================================================
chmod 600 "$ENV_FILE"
success ".env permissions set to 600."

# Source .env so subsequent steps can read all variables.
set -o allexport
# shellcheck source=/dev/null
source "$ENV_FILE"
set +o allexport

# Validate that required MQTT variables are present and not placeholder values.
for VAR in MQTT_POLVERINE_USER MQTT_POLVERINE_PASS MQTT_NODERED_USER MQTT_NODERED_PASS MQTT_CYD_USER MQTT_CYD_PASS; do
    VAL="${!VAR:-}"
    if [[ -z "$VAL" || "$VAL" == CHANGE_ME* ]]; then
        error ".env is missing or has a placeholder value for ${VAR}."
        error "Edit .env and set real values for all MQTT_*_USER / MQTT_*_PASS variables before running setup.sh."
        exit 1
    fi
done

# =============================================================================
# 6. Create Mosquitto passwd file
# =============================================================================
PASSWD_FILE="${SCRIPT_DIR}/mosquitto/passwd"

if [[ -f "$PASSWD_FILE" ]]; then
    warn "Mosquitto passwd file already exists at ${PASSWD_FILE}. Skipping creation."
    warn "Delete ${PASSWD_FILE} and re-run setup.sh to regenerate it."
else
    info "Creating Mosquitto passwd file from .env credentials..."

    # Use `docker run --rm` to avoid needing mosquitto_passwd on the host.
    # First pass (-c) creates the file; subsequent passes append users.
    docker run --rm \
        -v "${SCRIPT_DIR}/mosquitto:/mosquitto/config" \
        eclipse-mosquitto:2 \
        mosquitto_passwd -b -c /mosquitto/config/passwd \
        "${MQTT_POLVERINE_USER}" "${MQTT_POLVERINE_PASS}"

    docker run --rm \
        -v "${SCRIPT_DIR}/mosquitto:/mosquitto/config" \
        eclipse-mosquitto:2 \
        mosquitto_passwd -b /mosquitto/config/passwd \
        "${MQTT_NODERED_USER}" "${MQTT_NODERED_PASS}"

    docker run --rm \
        -v "${SCRIPT_DIR}/mosquitto:/mosquitto/config" \
        eclipse-mosquitto:2 \
        mosquitto_passwd -b /mosquitto/config/passwd \
        "${MQTT_CYD_USER}" "${MQTT_CYD_PASS}"

    chmod 600 "$PASSWD_FILE"
    success "Mosquitto passwd file created at ${PASSWD_FILE} (permissions: 600)."
fi

# =============================================================================
# 7. Create mosquitto/acl if missing
# =============================================================================
ACL_FILE="${SCRIPT_DIR}/mosquitto/acl"

if [[ ! -f "$ACL_FILE" ]]; then
    warn "mosquitto/acl not found — creating a minimal deny-all placeholder."
    cat > "$ACL_FILE" <<'ACLTEMPLATE'
# Polverine Mosquitto ACL — placeholder created by setup.sh.
# Replace with the full ACL from mosquitto/acl in the repository.
# Without proper ACL entries all authenticated users will be denied all topics.
ACLTEMPLATE
    success "Created placeholder ${ACL_FILE}."
else
    info "mosquitto/acl already exists — not overwritten."
fi

# =============================================================================
# 8. Print summary
# =============================================================================
echo ""
echo -e "${BOLD}${GREEN}=====================================================${RESET}"
echo -e "${BOLD}${GREEN} Polverine — Setup complete${RESET}"
echo -e "${BOLD}${GREEN}=====================================================${RESET}"
echo ""
echo -e "${BOLD}Service URLs (replace <host-ip> with BROKER_HOST from .env):${RESET}"
echo "  Mosquitto MQTT      tcp://<host-ip>:1883"
echo "  Mosquitto WebSocket ws://<host-ip>:9001"
echo "  Node-RED editor     http://<host-ip>:1880"
echo "  InfluxDB UI         http://<host-ip>:8086"
echo "  Grafana UI          http://<host-ip>:3000"
echo ""
echo -e "${BOLD}Next steps:${RESET}"
echo "  1. Review .env — confirm BROKER_HOST and all passwords are correct."
echo "  2. Start the stack:"
echo "       cd ${SCRIPT_DIR} && ${COMPOSE_CMD} up -d"
echo "  3. Verify all healthchecks pass:"
echo "       ${COMPOSE_CMD} ps"
echo "  4. Node-RED credentials are injected at container startup." 
echo -e "       ${GREEN}Grafana read token is auto-generated at container startup.${RESET}"
echo "       No manual steps needed — just start the stack and Grafana's entrypoint"
echo "       will create a scoped read-only InfluxDB token automatically."
echo "  5. Flash Polverine firmware:"
echo "       Update firmware/polverine-sender/secret.h with BROKER_HOST and MQTT creds."
echo "       platformio run -t upload -e polverine"
echo "  6. Flash CYD display firmware:"
echo "       Update firmware/cyd-display/secret.h with BROKER_HOST and MQTT creds."
echo "       platformio run -t upload -e cyd"
echo "  7. Grafana dashboards auto-provision from grafana/provisioning/ on startup."
echo "     Open http://<host-ip>:3000 → Dashboards → Polverine folder."
echo ""
success "Setup script completed successfully. Follow the next steps to start the stack and flash devices."
