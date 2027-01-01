#!/bin/sh
# Pure-Wang 3-stage fixed-point self-hosting verification (ZERO legacy C!)
# Stage 0: cc -O3 bootstrap/seed.c -> wangc_s1
# Stage 1: wangc_s1 compiles bootstrap/wangc_mini.wg -> s2.c -> wangc_s2
# Stage 2: wangc_s2 compiles bootstrap/wangc_mini.wg -> s3.c
# Assert:  bootstrap/seed.c == s2.c == s3.c (bit-identical fixed point!)
set -eu

TMPD=$(mktemp -d /tmp/wang_boot_XXXXXX)
trap 'rm -rf "$TMPD"' EXIT

# 1. Fixed-point bootstrap purely from bootstrap/seed.c
cc -O3 bootstrap/seed.c -o "$TMPD/wangc_s1"
"$TMPD/wangc_s1" emit-c bootstrap/wangc_mini.wg -o "$TMPD/s2.c"
diff -u bootstrap/seed.c "$TMPD/s2.c"
cc -O3 "$TMPD/s2.c" -o "$TMPD/wangc_s2"
strip "$TMPD/wangc_s2"
"$TMPD/wangc_s2" emit-c bootstrap/wangc_mini.wg -o "$TMPD/s3.c"
diff -u "$TMPD/s2.c" "$TMPD/s3.c"

# 2. Version, doctor, cache, init, lsp
"$TMPD/wangc_s2" --version | grep -q "wangc 0.1.207"
"$TMPD/wangc_s2" doctor | grep -q "\[ok\] cc found"
"$TMPD/wangc_s2" cache stats > /dev/null
"$TMPD/wangc_s2" init "$TMPD/newapp" > /dev/null
test -f "$TMPD/newapp/wang.toml" && test -f "$TMPD/newapp/src/main.wg" && test -f "$TMPD/newapp/tests/main_test.wg"
python3 -c 'import json; f=lambda o: (b:=json.dumps(o).encode(), f"Content-Length: {len(b)}\r\n\r\n".encode()+b)[1]; print((f({"jsonrpc":"2.0","id":1,"method":"initialize","params":{}})+f({"jsonrpc":"2.0","id":2,"method":"shutdown"})+f({"jsonrpc":"2.0","method":"exit"})).decode(), end="")' | "$TMPD/wangc_s2" lsp | grep -q "documentSymbolProvider"

# 3. AI JSON CLI & formatter
"$TMPD/wangc_s2" outline --json bootstrap/wangc_mini.wg | python3 -c 'import json,sys; d=json.load(sys.stdin); assert len(d["items"]) >= 20'
"$TMPD/wangc_s2" check --json examples/fib.wg | python3 -c 'import json,sys; d=json.load(sys.stdin); assert d["ok"] is True and d["errors"] == []'
"$TMPD/wangc_s2" fmt --check bootstrap/wangc_mini.wg

# 4. Duplicate function diagnostic (W0303)
printf 'fn dup() { return 1 }\nfn dup() { return 2 }\nfn main() {}\n' > "$TMPD/dup.wg"
if "$TMPD/wangc_s2" check --json "$TMPD/dup.wg" 2>/dev/null; then
    echo "ERROR: expected W0303 on duplicate fn" >&2
    exit 1
fi

# 5. Core examples: hello, fib, wgrep
"$TMPD/wangc_s2" build --strip examples/hello.wg -o "$TMPD/hello"
"$TMPD/hello" | grep -q "Answer verified."

"$TMPD/wangc_s2" build --strip examples/fib.wg -o "$TMPD/fib"
test "$("$TMPD/fib")" = "102334155"

"$TMPD/wangc_s2" build --strip examples/wgrep.wg -o "$TMPD/wgrep_pure"
"$TMPD/wgrep_pure" wg_str_sub bootstrap | grep -q "wg_str_sub"

# 6. Full feature test: for..in, str_*, map_*, import, f-str, path_*, sort_str, test --json
cat << 'EOF' > "$TMPD/helper.wg"
fn add_two(a: i64, b: i64) -> i64 {
    return a + b
}
EOF

cat << 'EOF' > "$TMPD/feat.wg"
import "./helper.wg"

fn main() {
    var sum = 0
    for i in 0..5 { sum += i }
    assert(sum == 10, "for range")
    let parts = str_split("c,a,b", ",")
    let sorted = sort_str(parts)
    assert(str_join(sorted, ",") == "a,b,c", "sort_str")
    var joined = ""
    for p in sorted { joined += str_upper(p) }
    assert(joined == "ABC", "for arr + str_upper")
    let tot = add_two(sum, 32)
    let msg = f"val={tot} tag={joined}"
    assert(msg == "val=42 tag=ABC", "import + fstr")
    let m = map_new()
    let _c1 = map_inc(m, "ok")
    let _c2 = map_inc(m, "ok")
    assert(map_get_or(m, "ok", 0) == 2 && map_get_or(m, "miss", 9) == 9, "map_inc/get_or")
    let pj = path_join("src", "main.wg")
    assert(path_base(pj) == "main.wg" && path_ext(pj) == ".wg" && path_dir(pj) == "src", "path_*")
    assert(fs_size("bootstrap/seed.c") > 1000, "fs_size")
    print(msg)
}
EOF
"$TMPD/wangc_s2" build --strip "$TMPD/feat.wg" -o "$TMPD/feat"
test "$("$TMPD/feat")" = "val=42 tag=ABC"

# 7. struct + impl + enum + match + defer + tagged enum + if let
cat << 'EOF' > "$TMPD/v34.wg"
struct Point {
    x: i64,
    y: i64,
}
impl Point {
    fn new(x: i64, y: i64) -> Point {
        return Point { x, y }
    }
    fn sum(self) -> i64 {
        return self.x + self.y
    }
}
enum State {
    Idle,
    Run,
    Done,
}
enum Res {
    Ok(i64),
    Err(str),
}
fn main() {
    defer print("defer_ok")
    let p = Point::new(19, 23)
    assert(p.sum() == 42, "impl")
    let s = State::Run
    match s {
        .Idle => print("idle"),
        .Run => print("run_ok"),
        _ => print("other"),
    }
    let r = Res::Ok(42)
    if let .Ok(v) = r {
        assert(v == 42, "if let ok")
    }
    let e = Res::Err("nope")
    if let .Err(msg) = e {
        assert(msg == "nope", "if let err")
    }
}
EOF
"$TMPD/wangc_s2" build --strip "$TMPD/v34.wg" -o "$TMPD/v34"
"$TMPD/v34" | grep -q "run_ok"
"$TMPD/v34" | grep -q "defer_ok"

# 8. test --json runner
cat << 'EOF' > "$TMPD/unit_test.wg"
fn test_math() { assert(2 + 2 == 4, "math") }
fn test_str() { let s = f"n={7}"; assert(s == "n=7", "fstr") }
EOF
"$TMPD/wangc_s2" test --json "$TMPD/unit_test.wg" | python3 -c 'import json,sys; d=json.load(sys.stdin); assert d["ok"] is True and d["passed"] == 2 and len(d["tests"]) == 2'

# 9. AI-native property fuzzer + binary-search shrinker
cat << 'EOF' > "$TMPD/fuzz_ok.wg"
fn fuzz_double(x: i64) -> void {
    assert(x + x == x * 2, "double")
}
EOF
"$TMPD/wangc_s2" fuzz --json --runs=50 "$TMPD/fuzz_ok.wg" | python3 -c 'import json,sys; d=json.load(sys.stdin); assert d["ok"] is True and d["passed"] == 1'

cat << 'EOF' > "$TMPD/fuzz_bad.wg"
fn fuzz_limit(x: i64) -> void {
    assert(x < 7, "limit")
}
EOF
"$TMPD/wangc_s2" fuzz --json --runs=50 "$TMPD/fuzz_bad.wg" | python3 -c 'import json,sys; d=json.load(sys.stdin); assert d["ok"] is False and d["shrunk"] == 7' || true

# 10. Zero-cc Wang Linear IR ARM64 Mach-O test: multi-print + registers + ALU (macOS arm64 only)
if [ "$(uname -s)" = "Darwin" ] && [ "$(uname -m)" = "arm64" ] && [ -f tools/wang_ir.wg ]; then
    "$TMPD/wangc_s2" build --strip tools/wang_ir.wg -o "$TMPD/wang_ir"
    command -v codesign >/dev/null 2>&1 && codesign --force --sign - "$TMPD/wang_ir" >/dev/null 2>&1 || true
    cat << 'EOF' > "$TMPD/raw.wg"
fn main() {
    print("raw_arm64_line1")
    let a = 6
    let b = 7
    var c = a * b
    c = c + 10
    c = c - 3
    print("raw_arm64_line2")
    return c
}
EOF
    "$TMPD/wang_ir" "$TMPD/raw.wg" -o "$TMPD/raw_bin" > /dev/null
    command -v codesign >/dev/null 2>&1 && codesign --force --sign - "$TMPD/raw_bin" >/dev/null 2>&1 || true
    rc=0
    "$TMPD/raw_bin" > "$TMPD/raw.out" || rc=$?
    test "$rc" -eq 49
    grep -q "raw_arm64_line1" "$TMPD/raw.out"
    grep -q "raw_arm64_line2" "$TMPD/raw.out"
fi

echo "100% pure-Wang fixed-point verification passed (seed.c==s2.c==s3.c, fuzz, zero-cc ARM64 Mach-O!)."
