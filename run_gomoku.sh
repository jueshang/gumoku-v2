#!/usr/bin/env bash
set -euo pipefail

ROOT="$(cd "$(dirname "$0")" && pwd)"
cd "$ROOT"

# load .env
set -a
if [ -f .env ]; then
  # shellcheck disable=SC1091
  source .env
fi
set +a

PORT="${1:-8080}"
BIN="$ROOT/build/gomoku_server"

if [ ! -x "$BIN" ]; then
  echo "[ERR] $BIN not found or not executable. Build first:"
  echo "  cd $ROOT && mkdir -p build && cd build && cmake .. && make -j"
  exit 1
fi

echo "[RUN] gomoku_server port=$PORT"
echo "[DB] host=${HTTP_DB_HOST:-} port=${HTTP_DB_PORT:-} user=${HTTP_DB_USER:-} name=${HTTP_DB_NAME:-}"

exec "$BIN" "$PORT"
