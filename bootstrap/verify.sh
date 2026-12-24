#!/bin/sh
# Reproducible 3-stage fixed-point self-hosting verification
# Stage 0: C wangc builds bootstrap/wangc_mini.wg -> wangc_s1
# Stage 1: wangc_s1 compiles bootstrap/wangc_mini.wg -> s2.c -> wangc_s2
# Stage 2: wangc_s2 compiles bootstrap/wangc_mini.wg -> s3.c
# Assert:  s2.c == s3.c (bit-identical fixed point!)
set -eu

TMPD=$(mktemp -d /tmp/wang_boot_XXXXXX)
trap 'rm -rf "$TMPD"' EXIT

# Build Stage-0 tools
./wangc build --strip bootstrap/lexer.wg -o "$TMPD/lexer"
./wangc build --strip bootstrap/wangc_mini.wg -o "$TMPD/wangc_s1"

# 1. Self-lex bootstrap/lexer.wg
"$TMPD/lexer" bootstrap/lexer.wg --json | python3 -c 'import json,sys; d=json.load(sys.stdin); assert d["count"] > 1000 and d["tokens"][-1]["kind"] == "EOF"'

# 2. Fixed-point self-hosting bootstrap: wangc_s1 -> s2.c -> wangc_s2 -> s3.c
"$TMPD/wangc_s1" emit-c bootstrap/wangc_mini.wg -o "$TMPD/s2.c"
cc -O3 "$TMPD/s2.c" -o "$TMPD/wangc_s2"
strip "$TMPD/wangc_s2"
"$TMPD/wangc_s2" emit-c bootstrap/wangc_mini.wg -o "$TMPD/s3.c"
diff -u "$TMPD/s2.c" "$TMPD/s3.c"

# 3. AI-friendly JSON CLI + self-hosted fmt checks on Stage-2 compiler
"$TMPD/wangc_s2" outline --json bootstrap/wangc_mini.wg | python3 -c 'import json,sys; d=json.load(sys.stdin); assert len(d["items"]) >= 18'
"$TMPD/wangc_s2" check --json examples/fib.wg | python3 -c 'import json,sys; d=json.load(sys.stdin); assert d["ok"] is True and d["errors"] == []'
"$TMPD/wangc_s2" fmt --check bootstrap/wangc_mini.wg

# 4. Byte-for-byte parity on hello.wg and fib.wg (Stage-2 vs C wangc)
for ex in hello fib; do
    "$TMPD/wangc_s2" emit-c "examples/$ex.wg" -o "$TMPD/$ex.c"
    cc -O3 "$TMPD/$ex.c" -o "$TMPD/$ex"
    ./wangc run "examples/$ex.wg" > "$TMPD/${ex}_c.out"
    "$TMPD/$ex" > "$TMPD/${ex}_wg.out"
    diff -u "$TMPD/${ex}_c.out" "$TMPD/${ex}_wg.out"
done

# 5. Stage-2 feature parity: for..in range, for..in array, str_split/upper/lower/replace, map_inc/get_or
cat << 'EOF' > "$TMPD/feat.wg"
fn main() {
    var sum = 0
    for i in 0..5 {
        sum += i
    }
    assert(sum == 10, "for range")
    let parts = str_split("a,b,c", ",")
    var joined = ""
    for p in parts {
        joined += str_upper(p)
    }
    assert(joined == "ABC", "for arr + str_split + str_upper")
    assert(str_replace("hello wang", "wang", "kara") == "hello kara", "str_replace")
    assert(str_lower("KARAWANG") == "karawang", "str_lower")
    assert(str_to_i64("42") == 42, "str_to_i64")
    let m = map_new()
    let _c1 = map_inc(m, "ok")
    let _c2 = map_inc(m, "ok")
    assert(map_get_or(m, "ok", 0) == 2 && map_get_or(m, "miss", 9) == 9, "map_inc/get_or")
    print("feat_ok")
}
EOF
"$TMPD/wangc_s2" emit-c "$TMPD/feat.wg" -o "$TMPD/feat.c"
cc -O3 "$TMPD/feat.c" -o "$TMPD/feat"
./wangc run "$TMPD/feat.wg" > "$TMPD/feat_c.out"
"$TMPD/feat" > "$TMPD/feat_wg.out"
diff -u "$TMPD/feat_c.out" "$TMPD/feat_wg.out"

echo "Fixed-point self-hosting verification passed (lexer + s2.c==s3.c + fmt + AI JSON + hello/fib/feat parity)."
