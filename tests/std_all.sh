#!/bin/sh
# tests/std_all.sh — Offline regression gate covering all 25 std/*.wg modules
# plus arena/bytes/jparse/poll runtime tests.
# Skips only external-library or live-network tests (sqlite_test, tls_test, http_tls_test).
set -eu

WANGC="${1:-./wangc}"
TMPD="$(mktemp -d)"
trap 'rm -rf "$TMPD"' EXIT

run_one() {
    name="$1"
    expect="$2"
    src="tests/${name}.wg"
    bin="$TMPD/${name}"
    "$WANGC" build --strip "$src" -o "$bin"
    command -v codesign >/dev/null 2>&1 && codesign --force --sign - "$bin" >/dev/null 2>&1 || true
    out="$("$bin")"
    echo "$out" | grep -q "$expect" || {
        echo "FAIL $name: expected '$expect', got: $out" >&2
        exit 1
    }
    echo "[PASS] $name"
}

run_one arena_test "ARENA_SCOPE_100K_FLAT_PASS"
run_one auth_test "AUTH_TEST_ALL_PASS"
run_one bit_test "BIT_TEST_ALL_PASS"
run_one bytes_v2_test "BYTES_V2_TEST_ALL_PASS"
run_one color_test "COLOR_TEST_ALL_PASS"
run_one codec_test "CODEC_TEST_ALL_PASS"
run_one config_test "CONFIG_TEST_ALL_PASS"
run_one csv_test "CSV_TEST_ALL_PASS"
run_one diff_test "DIFF_TEST_ALL_PASS"
run_one flags_test "FLAGS_TEST_ALL_PASS"
run_one dns_test "DNS_TEST_ALL_PASS"
run_one duration_test "DURATION_TEST_ALL_PASS"
run_one glob_test "GLOB_TEST_ALL_PASS"
run_one heap_test "HEAP_TEST_ALL_PASS"
run_one hex_test "HEX_TEST_ALL_PASS"
run_one ini_test "INI_TEST_ALL_PASS"
run_one http_server_extras_test "HTTP_SERVER_EXTRAS_TEST_ALL_PASS"
run_one http_server_test "HTTP_SERVER_TEST_ALL_PASS"
run_one jparse_test "JPARSE_TEST_ALL_PASS"
run_one json_test "JSON_TEST_ALL_PASS"
run_one json_utf8_test "JSON_UTF8_TEST_ALL_PASS"
run_one kv_test "KV_TEST_ALL_PASS"
run_one markdown_test "MARKDOWN_TEST_ALL_PASS"
run_one math_test "MATH_TEST_ALL_PASS"
run_one poll_test "POLL_TEST_ALL_PASS"
run_one queue_test "QUEUE_TEST_ALL_PASS"
run_one rand_test "RAND_TEST_ALL_PASS"
run_one regex_test "REGEX_TEST_ALL_PASS"
run_one retry_test "RETRY_TEST_ALL_PASS"
run_one sha256_test "SHA256_TEST_ALL_PASS"
run_one size_test "SIZE_TEST_ALL_PASS"
run_one set_test "SET_TEST_ALL_PASS"
run_one sort_test "SORT_TEST_ALL_PASS"
run_one stats_test "STATS_TEST_ALL_PASS"
run_one str_test "STR_TEST_ALL_PASS"
run_one table_test "TABLE_TEST_ALL_PASS"
run_one template_log_test "TEMPLATE_LOG_TEST_ALL_PASS"
run_one util_test "UTIL_TEST_ALL_PASS"
run_one uuid_semver_test "UUID_SEMVER_TEST_ALL_PASS"
run_one web_sec_test "WEB_SEC_TEST_ALL_PASS"

# Loopback HTTP/1.1 client test (std/http.wg)
"$WANGC" build --strip tests/http_test.wg -o "$TMPD/http_test"
command -v codesign >/dev/null 2>&1 && codesign --force --sign - "$TMPD/http_test" >/dev/null 2>&1 || true
python3 - "$TMPD/http_test" <<'PYEOF'
import http.server, subprocess, sys, threading
class H(http.server.BaseHTTPRequestHandler):
    def log_message(self, *a): pass
    def do_GET(self):
        if self.path == "/ping":
            b = b"pong-wang"
            self.send_response(200); self.send_header("X-Wang", "wave11")
            self.send_header("Content-Length", str(len(b))); self.end_headers(); self.wfile.write(b)
        elif self.path == "/chunked":
            self.send_response(200); self.send_header("Transfer-Encoding", "chunked"); self.end_headers()
            for ch in (b"hello-", b"chunked-", b"world"):
                self.wfile.write(f"{len(ch):x}\r\n".encode() + ch + b"\r\n")
            self.wfile.write(b"0\r\n\r\n")
        else:
            b = b"nope"
            self.send_response(404); self.send_header("Content-Length", str(len(b))); self.end_headers(); self.wfile.write(b)
    def do_POST(self):
        n = int(self.headers.get("Content-Length", "0"))
        body = b"ECHO:" + self.rfile.read(n)
        self.send_response(201); self.send_header("Content-Length", str(len(body))); self.end_headers(); self.wfile.write(body)
srv = http.server.HTTPServer(("127.0.0.1", 0), H)
port = str(srv.server_address[1])
t = threading.Thread(target=srv.serve_forever, daemon=True); t.start()
try:
    out = subprocess.check_output([sys.argv[1], port], text=True).strip()
    assert out == "HTTP_TEST_ALL_PASS", f"http_test got {out!r}"
finally:
    srv.shutdown()
PYEOF
echo "[PASS] http_test"

echo "STD_ALL_PASS (41/41 offline suites)"
