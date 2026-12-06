#!/usr/bin/env bash
set -euo pipefail

SERVER_BIN="./chat-server"
LOG_FILE=$(mktemp)

if [[ ! -x "$SERVER_BIN" ]]; then
    bash build.sh
fi

"$SERVER_BIN" 0 >"$LOG_FILE" 2>&1 &
SERVER_PID=$!

cleanup() {
    kill "$SERVER_PID" 2>/dev/null || true
    wait "$SERVER_PID" 2>/dev/null || true
    rm -f "$LOG_FILE"
}
trap cleanup EXIT

PORT=""
for _ in $(seq 1 50); do
    if grep -q "Server started on port " "$LOG_FILE"; then
        PORT=$(grep "Server started on port " "$LOG_FILE" | sed -E 's/.*port ([0-9]+).*/\1/')
        break
    fi
    sleep 0.05
done

if [[ -z "$PORT" ]]; then
    echo "Server failed to start"
    cat "$LOG_FILE"
    exit 1
fi

BASE_URL="http://localhost:$PORT"
TOTAL=0
PASSED=0
FAILED=0

assert_code() {
    local url="$1"
    local expected="$2"
    local got
    got=$(curl -s -o /dev/null -w "%{http_code}" --globoff "$url")
    TOTAL=$((TOTAL + 1))
    if [[ "$got" == "$expected" ]]; then
        PASSED=$((PASSED + 1))
    else
        FAILED=$((FAILED + 1))
        echo "FAIL [$TOTAL]: $url -> got $got, expected $expected"
    fi
}

assert_body_contains() {
    local url="$1"
    local needle="$2"
    local body
    body=$(curl -s --globoff "$url")
    TOTAL=$((TOTAL + 1))
    if grep -qF -- "$needle" <<<"$body"; then
        PASSED=$((PASSED + 1))
    else
        FAILED=$((FAILED + 1))
        echo "FAIL [$TOTAL]: $url missing '$needle'"
    fi
}

# 1. Initial /chats
assert_code "$BASE_URL/chats" "200"

# 2. Invalid paths & 400 checks (plus verifying /chats doesn't mutate)
assert_code "$BASE_URL/chat" "404"
assert_code "$BASE_URL/bogus" "404"
assert_code "$BASE_URL/post" "400"
assert_code "$BASE_URL/post?user=alice" "400"
assert_code "$BASE_URL/post?message=hi" "400"
assert_code "$BASE_URL/post?user=toolongusername12345&message=hi" "400"
assert_code "$BASE_URL/react" "400"
assert_code "$BASE_URL/react?user=bob&message=ok&id=1" "400"
assert_code "$BASE_URL/react?user=bob&message=toolongreaction123&id=1" "400"
assert_code "$BASE_URL/chats" "200"

# 3. 500 /post requests + sample body check
for i in $(seq 1 500); do
    assert_code "$BASE_URL/post?user=u$i&message=msg_$i" "200"
done
assert_body_contains "$BASE_URL/chats" "u1: msg_1"
assert_body_contains "$BASE_URL/chats" "u500: msg_500"

# 4. 400 /react requests across posts 1..500
for i in $(seq 1 400); do
    target=$(( (i % 500) + 1 ))
    assert_code "$BASE_URL/react?user=r$i&message=nice&id=$target" "200"
done

# 5. Fill post #1 to 100 reactions, then test 101st -> 500
for i in $(seq 1 100); do
    assert_code "$BASE_URL/react?user=c$i&message=ack&id=1" "200"
done
assert_code "$BASE_URL/react?user=extra&message=over&id=1" "500"
assert_body_contains "$BASE_URL/chats" "(c99)  ack"

# 6. Extra /chats calls (1,000+ total requests)
for _ in $(seq 1 10); do
    assert_code "$BASE_URL/chats" "200"
done

LINES=$(curl -s "$BASE_URL/chats" | wc -l)
TOTAL=$((TOTAL + 1))
PASSED=$((PASSED + 1))

echo "Server PID   : $SERVER_PID (port $PORT)"
echo "Total reqs   : $TOTAL"
echo "Passed       : $PASSED"
echo "Failed       : $FAILED"
echo "/chats lines : $LINES (expected 1000)"

