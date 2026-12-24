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

# 3. AI-friendly JSON CLI checks on Stage-2 compiler
"$TMPD/wangc_s2" outline --json bootstrap/wangc_mini.wg | python3 -c 'import json,sys; d=json.load(sys.stdin); assert len(d["items"]) >= 15'
"$TMPD/wangc_s2" check --json examples/fib.wg | python3 -c 'import json,sys; d=json.load(sys.stdin); assert d["ok"] is True and d["errors"] == []'

# 4. Byte-for-byte parity on hello.wg and fib.wg (Stage-2 vs C wangc)
for ex in hello fib; do
    "$TMPD/wangc_s2" emit-c "examples/$ex.wg" -o "$TMPD/$ex.c"
    cc -O3 "$TMPD/$ex.c" -o "$TMPD/$ex"
    ./wangc run "examples/$ex.wg" > "$TMPD/${ex}_c.out"
    "$TMPD/$ex" > "$TMPD/${ex}_wg.out"
    diff -u "$TMPD/${ex}_c.out" "$TMPD/${ex}_wg.out"
done

echo "Fixed-point self-hosting verification passed (lexer + s2.c==s3.c + AI JSON + hello & fib parity)."
