#!/usr/bin/env bash
# Smoke tests for c_server: starts the built binary against a scratch config
# on a throwaway port, hits it with curl (and nc for a malformed request),
# and asserts the expected HTTP status codes. Run via `make test`.
set -uo pipefail

REPO_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
BIN="$REPO_ROOT/build/c_server"
PORT=16969
BASE_URL="http://127.0.0.1:$PORT"

if [ ! -x "$BIN" ]; then
    echo "smoke_test: $BIN not found, run 'make' first" >&2
    exit 1
fi

WORKDIR="$(mktemp -d)"
SERVER_PID=""

cleanup() {
    if [ -n "$SERVER_PID" ]; then
        kill "$SERVER_PID" 2>/dev/null
        wait "$SERVER_PID" 2>/dev/null
    fi
    rm -rf "$WORKDIR"
}
trap cleanup EXIT

cat > "$WORKDIR/c_server.conf" <<EOF
port = $PORT
backlog = 10
cache_max_entries = 64
document_root = $REPO_ROOT/srv/www
error_root = $REPO_ROOT/share/errors
log_file = $WORKDIR/access.log
EOF

# exec replaces this subshell with the server binary, so \$! below is the
# server's own PID (not an intermediate shell), making cleanup's kill reliable.
bash -c "cd '$WORKDIR' && exec '$BIN'" &
SERVER_PID=$!

for _ in $(seq 1 20); do
    curl -s -o /dev/null "$BASE_URL/" && break
    sleep 0.1
done

PASS=0
FAIL=0

check_status() {
    local description="$1" expected="$2" actual="$3"
    if [ "$actual" = "$expected" ]; then
        echo "PASS: $description (got $actual)"
        PASS=$((PASS + 1))
    else
        echo "FAIL: $description (expected $expected, got ${actual:-<none>})"
        FAIL=$((FAIL + 1))
    fi
}

status=$(curl -s -o /dev/null -w '%{http_code}' "$BASE_URL/")
check_status "GET / -> 200" "200" "$status"

status=$(curl -s -o /dev/null -w '%{http_code}' "$BASE_URL/does-not-exist.html")
check_status "GET /does-not-exist.html -> 404" "404" "$status"

status=$(curl -s -o /dev/null -w '%{http_code}' -X POST "$BASE_URL/")
check_status "POST / -> 405" "405" "$status"

status=$(curl -s -o /dev/null -w '%{http_code}' "$BASE_URL/index.xyz")
check_status "GET /index.xyz -> 415" "415" "$status"

if command -v nc >/dev/null 2>&1; then
    status=$(printf 'GARBAGE\r\n\r\n' | timeout 2 nc 127.0.0.1 "$PORT" | head -1 | grep -oE '[0-9]{3}' | head -1)
    check_status "malformed request -> 400" "400" "$status"
else
    echo "SKIP: malformed request -> 400 (nc not available)"
fi

echo
echo "$PASS passed, $FAIL failed"

[ "$FAIL" -eq 0 ]
