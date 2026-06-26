#!/usr/bin/env bash
set -Eeuo pipefail

# Default ports used by GenieACS UI inside the container.
# docker-compose.yml maps Windows host port 3000 -> container 3000
# and Windows host port 3443 -> container 3443.
: "${GENIEACS_UI_HTTP_PORT:=3000}"
: "${GENIEACS_UI_HTTPS_PORT:=3443}"
: "${GENIEACS_CWMP_HTTP_PORT:=7547}"
: "${GENIEACS_CWMP_HTTPS_PORT:=7548}"
: "${GENIEACS_NBI_HTTP_PORT:=7557}"
: "${GENIEACS_NBI_HTTPS_PORT:=7558}"
: "${GENIEACS_FS_HTTP_PORT:=7567}"
: "${GENIEACS_FS_HTTPS_PORT:=7568}"

# HTTPS needs a certificate and private key. docker-compose.yml mounts
# the Windows ./certs folder to /certs inside the container, so these
# paths point to the cert/key files used by the HTTPS UI process.
: "${GENIEACS_SSL_CERT:=/certs/genieacs.crt}"
: "${GENIEACS_SSL_KEY:=/certs/genieacs.key}"
: "${GENIEACS_UI_SSL_CERT:=$GENIEACS_SSL_CERT}"
: "${GENIEACS_UI_SSL_KEY:=$GENIEACS_SSL_KEY}"
: "${GENIEACS_CWMP_SSL_CERT:=$GENIEACS_SSL_CERT}"
: "${GENIEACS_CWMP_SSL_KEY:=$GENIEACS_SSL_KEY}"
: "${GENIEACS_NBI_SSL_CERT:=$GENIEACS_SSL_CERT}"
: "${GENIEACS_NBI_SSL_KEY:=$GENIEACS_SSL_KEY}"
: "${GENIEACS_FS_SSL_CERT:=$GENIEACS_SSL_CERT}"
: "${GENIEACS_FS_SSL_KEY:=$GENIEACS_SSL_KEY}"
: "${GENIEACS_CERT_EXTRA_SAN:=}"

# MongoDB runs inside this same all-in-one ACS container for the lab.
: "${MONGODB_DBPATH:=/data/db}"
: "${MONGODB_PORT:=27017}"
: "${GENIEACS_MONGODB_CONNECTION_URL:=mongodb://127.0.0.1:27017/genieacs}"

# GenieACS UI needs a JWT secret. If the user did not provide one through
# .env/docker-compose.yml, create a temporary random value for this run.
if [[ -z "${GENIEACS_UI_JWT_SECRET:-}" ]]; then
  GENIEACS_UI_JWT_SECRET="$(node -e "console.log(require('crypto').randomBytes(32).toString('hex'))")"
  export GENIEACS_UI_JWT_SECRET
  echo "Generated a temporary GENIEACS_UI_JWT_SECRET for this container."
fi

export GENIEACS_MONGODB_CONNECTION_URL

pids=()
names=()

# Stop every background service when the container receives a stop signal.
terminate() {
  echo "Stopping ACS services..."
  for pid in "${pids[@]}"; do
    kill "$pid" 2>/dev/null || true
  done
  wait || true
}

trap terminate INT TERM

# Start one service in the background and remember its PID so the script
# can monitor it and stop the whole container if one service exits.
start_service() {
  local name="$1"
  shift

  echo "Starting ${name}: $*"
  "$@" &
  pids+=("$!")
  names+=("$name")
}

# Create required runtime directories before starting MongoDB/GenieACS.
mkdir -p "$MONGODB_DBPATH" "$(dirname "$GENIEACS_SSL_CERT")" /opt/genieacs/ext /var/log/genieacs

# If cert/key files are missing, generate a self-signed certificate for
# lab HTTPS access. For real HTTPS, replace these files in ./certs.
if [[ ! -s "$GENIEACS_SSL_CERT" || ! -s "$GENIEACS_SSL_KEY" ]]; then
  echo "Generating self-signed HTTPS certificate..."
  san="DNS:localhost,DNS:acs,DNS:genieacs,IP:127.0.0.1"
  if [[ -n "$GENIEACS_CERT_EXTRA_SAN" ]]; then
    san="${san},${GENIEACS_CERT_EXTRA_SAN}"
  fi
  openssl req -x509 -newkey rsa:2048 -nodes -sha256 -days 365 \
    -keyout "$GENIEACS_SSL_KEY" \
    -out "$GENIEACS_SSL_CERT" \
    -subj "/CN=localhost" \
    -addext "subjectAltName=${san}"
fi

# Make sure GenieACS can read the HTTPS certificate and private key.
chmod 644 "$GENIEACS_SSL_CERT" "$GENIEACS_SSL_KEY"

# Start the local MongoDB database used by GenieACS.
start_service "mongo" mongod --quiet --bind_ip 127.0.0.1 --port "$MONGODB_PORT" --dbpath "$MONGODB_DBPATH"

# Wait until MongoDB is ready before starting GenieACS services.
for attempt in $(seq 1 60); do
  if mongosh --quiet "mongodb://127.0.0.1:${MONGODB_PORT}/admin" --eval "db.adminCommand({ ping: 1 }).ok" >/dev/null 2>&1; then
    break
  fi

  if [[ "$attempt" == "60" ]]; then
    echo "MongoDB did not become ready in time." >&2
    terminate
    exit 66
  fi

  sleep 1
done

# Start the core GenieACS daemons over HTTP and HTTPS.
start_service "cwmp-http" env \
  -u GENIEACS_CWMP_SSL_CERT -u GENIEACS_CWMP_SSL_KEY \
  GENIEACS_CWMP_PORT="$GENIEACS_CWMP_HTTP_PORT" genieacs-cwmp

start_service "cwmp-https" env \
  GENIEACS_CWMP_PORT="$GENIEACS_CWMP_HTTPS_PORT" \
  GENIEACS_CWMP_SSL_CERT="$GENIEACS_CWMP_SSL_CERT" \
  GENIEACS_CWMP_SSL_KEY="$GENIEACS_CWMP_SSL_KEY" \
  genieacs-cwmp

start_service "nbi-http" env \
  -u GENIEACS_NBI_SSL_CERT -u GENIEACS_NBI_SSL_KEY \
  GENIEACS_NBI_PORT="$GENIEACS_NBI_HTTP_PORT" genieacs-nbi

start_service "nbi-https" env \
  GENIEACS_NBI_PORT="$GENIEACS_NBI_HTTPS_PORT" \
  GENIEACS_NBI_SSL_CERT="$GENIEACS_NBI_SSL_CERT" \
  GENIEACS_NBI_SSL_KEY="$GENIEACS_NBI_SSL_KEY" \
  genieacs-nbi

start_service "fs-http" env \
  -u GENIEACS_FS_SSL_CERT -u GENIEACS_FS_SSL_KEY \
  GENIEACS_FS_PORT="$GENIEACS_FS_HTTP_PORT" genieacs-fs

start_service "fs-https" env \
  GENIEACS_FS_PORT="$GENIEACS_FS_HTTPS_PORT" \
  GENIEACS_FS_SSL_CERT="$GENIEACS_FS_SSL_CERT" \
  GENIEACS_FS_SSL_KEY="$GENIEACS_FS_SSL_KEY" \
  genieacs-fs

# HTTP UI:
# env -u removes GENIEACS_UI_SSL_CERT and GENIEACS_UI_SSL_KEY for this
# command only. Without those SSL variables, genieacs-ui serves plain HTTP
# on container port 3000, which docker-compose.yml publishes as host
# http://localhost:3000.
start_service "ui-http" env -u GENIEACS_UI_SSL_CERT -u GENIEACS_UI_SSL_KEY GENIEACS_UI_PORT="$GENIEACS_UI_HTTP_PORT" genieacs-ui

# HTTPS UI:
# This command keeps GENIEACS_UI_SSL_CERT and GENIEACS_UI_SSL_KEY in the
# environment, so genieacs-ui enables TLS using /certs/genieacs.crt and
# /certs/genieacs.key on container port 3443. docker-compose.yml publishes
# it as host https://localhost:3443.
start_service "ui-https" env GENIEACS_UI_PORT="$GENIEACS_UI_HTTPS_PORT" genieacs-ui

# Keep the container alive while all background services are healthy.
while true; do
  for i in "${!pids[@]}"; do
    pid="${pids[$i]}"
    if ! kill -0 "$pid" 2>/dev/null; then
      set +e
      wait "$pid"
      code="$?"
      set -e
      echo "Service ${names[$i]} exited with code ${code}; shutting down container."
      terminate
      exit "$code"
    fi
  done
  sleep 2
done
