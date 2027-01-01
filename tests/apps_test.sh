#!/bin/sh
# tests/apps_test.sh — Real end-to-end tests for apps/*.wg and opt-in SQLite3.
# Tests: tap_lint (valid/invalid/--json/--bump), wang_site (XSS escape + sitemap),
# sqlite_test (parameterized SQLite), and notes_api (fail-closed secret, JWT exp,
# CRUD, tenant isolation, SQLi, >16KB header drop, 429, 5k RSS soak, SIGTERM).
set -eu

WANGC="${1:-./wangc}"
TMP="$(mktemp -d /tmp/wg_apps_XXXXXX)"
trap 'rm -rf "$TMP"' EXIT

build_bin() {
    src="$1"
    out="$2"
    "$WANGC" build --strip "$src" -o "$out" >/dev/null
    command -v codesign >/dev/null 2>&1 && codesign --force --sign - "$out" >/dev/null 2>&1 || true
}

# 1. apps/tap_lint.wg
build_bin apps/tap_lint.wg "$TMP/tap_lint"
cat <<'EOF' > "$TMP/good.rb"
class Wang < Formula
  desc "Fast offline-first language"
  homepage "https://github.com/karawangdev/wang"
  url "https://github.com/karawangdev/wang/archive/refs/tags/v0.1.180.tar.gz"
  sha256 "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa"
  license "AGPL-3.0-only"

  def install
    system "make"
    bin.install "wangc"
  end

  test do
    assert_match "wangc 0.1.180", shell_output("#{bin}/wangc --version")
  end
end
EOF
cat <<'EOF' > "$TMP/bad.rb"
class Bad < Formula
  desc ""
  homepage "http://insecure.example"
  url "https://example.com/v0.1.2.tar.gz"
  sha256 "not-a-sha"
end
EOF
"$TMP/tap_lint" "$TMP/good.rb" >/dev/null
JOUT="$("$TMP/tap_lint" "$TMP/good.rb" --json)"
echo "$JOUT" | grep -q '"ok":true' || { echo "FAIL tap_lint good --json: $JOUT" >&2; exit 1; }
if "$TMP/tap_lint" "$TMP/bad.rb" >/dev/null 2>&1; then
    echo "FAIL tap_lint bad.rb should exit non-zero" >&2
    exit 1
fi
BOUT="$("$TMP/tap_lint" --bump "$TMP/good.rb" 0.1.181 bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb)"
echo "$BOUT" | grep -q 'v0.1.181' || { echo "FAIL tap_lint --bump: $BOUT" >&2; exit 1; }
echo "[PASS] apps/tap_lint"

# 2. apps/wang_site.wg
build_bin apps/wang_site.wg "$TMP/wang_site"
mkdir -p "$TMP/content" "$TMP/site_out"
cat <<'EOF' > "$TMP/content/hello.md"
---
title: "Hello <script>alert(1)</script>"
date: 2027-01-01
desc: "Test page"
---
# Welcome

Safe body with <img src=x onerror=alert(1)>.
EOF
"$TMP/wang_site" "$TMP/content" "$TMP/site_out" --title "Wang Docs" --base-url "https://example.com" >/dev/null
test -f "$TMP/site_out/index.html" || { echo "FAIL wang_site missing index.html" >&2; exit 1; }
test -f "$TMP/site_out/hello.html" || { echo "FAIL wang_site missing hello.html" >&2; exit 1; }
test -f "$TMP/site_out/sitemap.xml" || { echo "FAIL wang_site missing sitemap.xml" >&2; exit 1; }
if grep -q '<script>alert(1)</script>' "$TMP/site_out/hello.html" "$TMP/site_out/index.html"; then
    echo "FAIL wang_site XSS unescaped <script>" >&2
    exit 1
fi
grep -q '&lt;script&gt;alert(1)&lt;/script&gt;' "$TMP/site_out/hello.html" || { echo "FAIL wang_site missing escaped title" >&2; exit 1; }
grep -q 'https://example.com/hello.html' "$TMP/site_out/sitemap.xml" || { echo "FAIL wang_site sitemap missing URL" >&2; exit 1; }
echo "[PASS] apps/wang_site"

# 2b. Daily-driver CLI smoke (wfind, wtask, wtodo, wenv, wstat)
mkdir -p "$TMP/cli/sub"
printf 'alpha\n' > "$TMP/cli/one.wg"
printf 'beta\n' > "$TMP/cli/two.txt"
printf '// TODO: check glob\n' > "$TMP/cli/sub/three.wg"
build_bin examples/wfind.wg "$TMP/wfind"
test "$("$TMP/wfind" "$TMP/cli" --glob '**/*.wg' --sort | wc -l | tr -d ' ')" = "2" || { echo "FAIL wfind --glob" >&2; exit 1; }
build_bin examples/wtask.wg "$TMP/wtask"
printf 'ping: echo CLI_TASK_OK\n' > "$TMP/cli/tasks.txt"
"$TMP/wtask" ping --file "$TMP/cli/tasks.txt" | grep -q "OK: ping (" || { echo "FAIL wtask" >&2; exit 1; }
build_bin examples/wtodo.wg "$TMP/wtodo"
"$TMP/wtodo" "$TMP/cli" --glob '**/*.wg' --json | grep -q '"tag":"TODO"' || { echo "FAIL wtodo --glob --json" >&2; exit 1; }
build_bin examples/wenv.wg "$TMP/wenv"
printf 'PORT=8080\nHOST=localhost\n' > "$TMP/cli/.env"
printf 'PORT=\nHOST=\n' > "$TMP/cli/.env.example"
"$TMP/wenv" "$TMP/cli/.env" --example "$TMP/cli/.env.example" --json | grep -q '"ok":true' || { echo "FAIL wenv" >&2; exit 1; }
build_bin examples/wstat.wg "$TMP/wstat"
printf 'foo\tbar  foo\nbaz\n' > "$TMP/cli/stat.txt"
"$TMP/wstat" "$TMP/cli/stat.txt" --top 2 | grep -q "words=4" || { echo "FAIL wstat words=4" >&2; exit 1; }
build_bin examples/wdu.wg "$TMP/wdu"
"$TMP/wdu" "$TMP/cli" | grep -q "Total:" || { echo "FAIL wdu" >&2; exit 1; }
build_bin examples/wrepo.wg "$TMP/wrepo"
"$TMP/wrepo" "$TMP/cli" --json | grep -q '"files":' || { echo "FAIL wrepo --json" >&2; exit 1; }
build_bin examples/wtree.wg "$TMP/wtree"
"$TMP/wtree" "$TMP/cli" --glob '**/*.wg' | grep -q "three.wg" || { echo "FAIL wtree --glob" >&2; exit 1; }
# Remaining examples/w* CLIs (locking all 19 w* CLIs)
build_bin examples/wcat.wg "$TMP/wcat"
"$TMP/wcat" "$TMP/cli/one.wg" | grep -q "alpha" || { echo "FAIL wcat" >&2; exit 1; }
build_bin examples/wcp.wg "$TMP/wcp"
"$TMP/wcp" "$TMP/cli/one.wg" "$TMP/cli/one_copy.wg"
cmp -s "$TMP/cli/one.wg" "$TMP/cli/one_copy.wg" || { echo "FAIL wcp" >&2; exit 1; }
build_bin examples/wcsv.wg "$TMP/wcsv"
printf 'name,val\na,10\nb,20\n' > "$TMP/cli/data.csv"
"$TMP/wcsv" table "$TMP/cli/data.csv" | grep -q "20" || { echo "FAIL wcsv table" >&2; exit 1; }
build_bin examples/wdiff.wg "$TMP/wdiff"
printf 'line1\nline2\n' > "$TMP/cli/a.txt"
printf 'line1\nline3\n' > "$TMP/cli/b.txt"
"$TMP/wdiff" "$TMP/cli/a.txt" "$TMP/cli/b.txt" | grep -q "line3" || { echo "FAIL wdiff" >&2; exit 1; }
build_bin examples/whex.wg "$TMP/whex"
"$TMP/whex" "$TMP/cli/one.wg" --limit 16 | grep -q "61 6c 70 68 61" || { echo "FAIL whex" >&2; exit 1; }
build_bin examples/wjq.wg "$TMP/wjq"
printf '{"app":{"name":"wang"}}\n' > "$TMP/cli/sample.json"
"$TMP/wjq" app.name "$TMP/cli/sample.json" | grep -q "wang" || { echo "FAIL wjq" >&2; exit 1; }
build_bin examples/wjson_lint.wg "$TMP/wjson_lint"
"$TMP/wjson_lint" "$TMP/cli/sample.json" >/dev/null || { echo "FAIL wjson_lint" >&2; exit 1; }
build_bin examples/wlog.wg "$TMP/wlog"
printf '127.0.0.1 - - [01/Jan/2027:00:00:00 +0000] "GET /ok HTTP/1.1" 200 12\n{"status":500,"path":"/boom"}\n' > "$TMP/cli/access.log"
"$TMP/wlog" "$TMP/cli/access.log" --json | grep -q '"5xx":1' || { echo "FAIL wlog --json" >&2; exit 1; }
build_bin examples/wtail.wg "$TMP/wtail"
printf 'l1\nl2\nl3\n' > "$TMP/cli/lines.txt"
"$TMP/wtail" "$TMP/cli/lines.txt" -n 1 | grep -q "l3" || { echo "FAIL wtail" >&2; exit 1; }
build_bin examples/wuniq.wg "$TMP/wuniq"
printf 'dup\ndup\nuni\n' > "$TMP/cli/dup.txt"
"$TMP/wuniq" "$TMP/cli/dup.txt" --count | grep -q "dup" || { echo "FAIL wuniq" >&2; exit 1; }
build_bin examples/wwhich.wg "$TMP/wwhich"
"$TMP/wwhich" sh | grep -q "/sh" || { echo "FAIL wwhich" >&2; exit 1; }
echo "[PASS] examples/w* daily CLIs (19/19 CLIs)"

# 2c. Implicit tail return + -Werror=return-type guard
cat <<'EOF' > "$TMP/ret_ok.wg"
fn add_tail(a: i64, b: i64) -> i64 {
    let s = a + b
    s
}
fn greet(name: str) -> str { "hi " + name }
fn main() {
    let n = add_tail(2, 3)
    let g = greet("wang")
    print(f"{n}|{g}")
}
EOF
build_bin "$TMP/ret_ok.wg" "$TMP/ret_ok"
test "$("$TMP/ret_ok")" = "5|hi wang" || { echo "FAIL implicit return" >&2; exit 1; }
cat <<'EOF' > "$TMP/ret_bad.wg"
fn broken(x: i64) -> i64 {
    if x > 0 { return 1 }
}
fn main() { print(broken(1)) }
EOF
if "$WANGC" build "$TMP/ret_bad.wg" -o "$TMP/ret_bad" >/dev/null 2>&1; then
    echo "FAIL -Werror=return-type did not reject broken non-void fn" >&2
    exit 1
fi
echo "[PASS] implicit tail return + -Werror=return-type guard"

# 3. Check SQLite3 availability for sqlite_test & notes_api
if ! printf '#include <sqlite3.h>\nint main(void){return 0;}\n' | cc -x c - -lsqlite3 -o "$TMP/sq_chk" >/dev/null 2>&1; then
    echo "[SKIP] sqlite_test & apps/notes_api (libsqlite3-dev not installed)"
    echo "APPS_TEST_PASS (offline subset)"
    exit 0
fi

build_bin tests/sqlite_test.wg "$TMP/sqlite_test"
SQ_OUT="$("$TMP/sqlite_test")"
test "$SQ_OUT" = "SQLITE_TEST_ALL_PASS" || { echo "FAIL sqlite_test: $SQ_OUT" >&2; exit 1; }
echo "[PASS] tests/sqlite_test"

# 4. apps/notes_api.wg E2E + security + 5k RSS soak + SIGTERM
build_bin apps/notes_api.wg "$TMP/notes_api"
python3 - "$TMP/notes_api" "$TMP/notes.db" <<'PY'
import base64, hashlib, hmac, json, os, signal, socket, subprocess, sys, time, urllib.request, urllib.error

BIN = sys.argv[1]
DB_PATH = sys.argv[2]

def get_rss_kb(pid):
    out = subprocess.check_output(["ps", "-o", "rss=", "-p", str(pid)]).decode().strip()
    return int(out) if out else 0

def free_port():
    with socket.socket() as s:
        s.bind(("127.0.0.1", 0))
        return s.getsockname()[1]

def req(port, method, path, body=None, token=None):
    hdrs = {}
    data = None
    if body is not None:
        data = json.dumps(body).encode()
        hdrs["Content-Type"] = "application/json"
    if token:
        hdrs["Authorization"] = f"Bearer {token}"
    r = urllib.request.Request(f"http://127.0.0.1:{port}{path}", data=data, headers=hdrs, method=method)
    try:
        with urllib.request.urlopen(r, timeout=5) as resp:
            return resp.status, resp.read().decode()
    except urllib.error.HTTPError as e:
        return e.code, e.read().decode()

def wait_up(port):
    for _ in range(80):
        try:
            st, _ = req(port, "GET", "/health")
            if st == 200:
                return
        except Exception:
            pass
        time.sleep(0.05)
    raise RuntimeError("notes_api did not start")

env_empty = {k: v for k, v in os.environ.items() if k != "NOTES_JWT_SECRET"}
p_fail = subprocess.run([BIN, str(free_port())], env=env_empty, capture_output=True, text=True)
assert p_fail.returncode != 0 and "NOTES_JWT_SECRET" in p_fail.stderr, f"fail-closed failed: {p_fail.returncode} {p_fail.stderr}"

port = free_port()
secret = "s" * 40
proc = subprocess.Popen([BIN, str(port), DB_PATH, "100000"], env=dict(env_empty, NOTES_JWT_SECRET=secret), stdout=subprocess.PIPE, stderr=subprocess.PIPE)
try:
    wait_up(port)
    st, body = req(port, "GET", "/health")
    assert st == 200 and '"parameterized"' in body, (st, body)
    st, mbody = req(port, "GET", "/metrics")
    mj = json.loads(mbody)
    assert st == 200 and mj["requests_total"] >= 2 and "uptime_human" in mj and "arena_used_bytes" in mj, mj
    st, _ = req(port, "GET", "/notes")
    assert st == 401
    def b64u(b): return base64.urlsafe_b64encode(b).rstrip(b"=").decode()
    hdr = b64u(b'{"alg":"HS256","typ":"JWT"}')
    pld = b64u(b'{"sub":"alice","exp":100}')
    sig = b64u(hmac.new(secret.encode(), f"{hdr}.{pld}".encode(), hashlib.sha256).digest())
    st, _ = req(port, "GET", "/notes", token=f"{hdr}.{pld}.{sig}")
    assert st == 401, "expired JWT should fail with 401"
    _, body = req(port, "POST", "/auth/token", {"user": "alice"})
    tok_alice = json.loads(body)["token"]
    _, body = req(port, "POST", "/auth/token", {"user": "bob"})
    tok_bob = json.loads(body)["token"]
    sqli_title = "hi'); DROP TABLE notes; --"
    st, _ = req(port, "POST", "/notes", {"title": sqli_title, "body": "a'b\"c"}, token=tok_alice)
    assert st == 201
    st, _ = req(port, "POST", "/notes", {"title": "bob note", "body": "secret"}, token=tok_bob)
    assert st == 201
    st, body = req(port, "GET", "/notes", token=tok_alice)
    rows = json.loads(body)
    assert st == 200 and len(rows) == 1 and rows[0]["title"] == sqli_title, rows
    nid = rows[0]["id"]
    _, body = req(port, "POST", "/auth/token", {"user": "' OR 1=1 --"})
    tok_eve = json.loads(body)["token"]
    st, body = req(port, "GET", "/notes", token=tok_eve)
    assert st == 200 and json.loads(body) == [], (st, body)
    st, _ = req(port, "DELETE", "/notes/abc", token=tok_alice)
    assert st == 400
    st, _ = req(port, "DELETE", f"/notes/{nid}", token=tok_alice)
    assert st == 200

    with socket.create_connection(("127.0.0.1", port), timeout=5) as s:
        s.sendall(("GET /health HTTP/1.1\r\nHost: x\r\nX-Pad: " + ("A" * 20000) + "\r\n\r\n").encode())
        assert s.recv(1024) == b""

    def send_keepalive(n, tok):
        raw_req = f"GET /notes HTTP/1.1\r\nHost: 127.0.0.1\r\nAuthorization: Bearer {tok}\r\nConnection: keep-alive\r\n\r\n".encode()
        with socket.create_connection(("127.0.0.1", port), timeout=10) as s:
            for _ in range(n):
                s.sendall(raw_req)
                buf = b""
                while b"\r\n\r\n" not in buf:
                    chunk = s.recv(4096)
                    if not chunk:
                        raise RuntimeError("unexpected EOF in soak")
                    buf += chunk
                hdr, rest = buf.split(b"\r\n\r\n", 1)
                cl = 0
                for line in hdr.split(b"\r\n"):
                    if line.lower().startswith(b"content-length:"):
                        cl = int(line.split(b":", 1)[1].strip())
                while len(rest) < cl:
                    rest += s.recv(4096)
                assert b"200 OK" in hdr

    send_keepalive(500, tok_bob)
    rss_warm = get_rss_kb(proc.pid)
    t0 = time.time()
    send_keepalive(5000, tok_bob)
    dt = time.time() - t0
    rss_end = get_rss_kb(proc.pid)
    delta_kb = rss_end - rss_warm
    print(f"[PASS] apps/notes_api (5k soak {dt:.2f}s, {5000/dt:.0f} req/s, RSS {rss_warm}->{rss_end}KB, delta={delta_kb}KB)")
    assert delta_kb < 2048, f"RSS leak: +{delta_kb}KB"

    # Mixed write/read/delete SQLite WAL cycle (200 cycles)
    for k in range(200):
        st, _ = req(port, "POST", "/notes", {"title": f"t-{k}", "body": f"b-{k}"}, token=tok_alice)
        assert st == 201, f"mixed POST failed at {k}: {st}"
        st, body = req(port, "GET", "/notes", token=tok_alice)
        rows = json.loads(body)
        assert st == 200 and len(rows) == 1 and rows[0]["title"] == f"t-{k}", rows
        st, _ = req(port, "DELETE", f"/notes/{rows[0]['id']}", token=tok_alice)
        assert st == 200, f"mixed DELETE failed at {k}: {st}"

    proc.send_signal(signal.SIGTERM)
    assert proc.wait(timeout=5) == 0
    # Verify WAL database integrity cleanly after SIGTERM
    import sqlite3
    con = sqlite3.connect(DB_PATH)
    ic = con.execute("PRAGMA integrity_check;").fetchone()[0]
    con.close()
    assert ic == "ok", f"SQLite integrity_check failed: {ic}"
    print("[PASS] apps/notes_api (200 mixed POST/GET/DELETE + SQLite integrity_check=ok)")
finally:
    if proc.poll() is None:
        proc.kill()
        proc.wait()

# --dev mode + 429 rate limit
port2 = free_port()
proc2 = subprocess.Popen([BIN, "--dev", str(port2), ":memory:", "2"], env=env_empty, stdout=subprocess.PIPE, stderr=subprocess.PIPE)
try:
    wait_up(port2)
    req(port2, "GET", "/health")
    st3, _ = req(port2, "GET", "/health")
    assert st3 == 429, f"expected 429, got {st3}"
    proc2.send_signal(signal.SIGTERM)
    assert proc2.wait(timeout=5) == 0
finally:
    if proc2.poll() is None:
        proc2.kill()
        proc2.wait()
PY
echo "APPS_TEST_ALL_PASS"
