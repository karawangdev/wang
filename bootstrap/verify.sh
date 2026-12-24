#!/bin/sh
# Reproducible self-hosting parity check (bootstrap/wangc_mini.wg vs C wangc)
set -eu

TMPD=$(mktemp -d /tmp/wang_boot_XXXXXX)
trap 'rm -rf "$TMPD"' EXIT

./wangc build --strip bootstrap/lexer.wg -o "$TMPD/lexer"
./wangc build --strip bootstrap/wangc_mini.wg -o "$TMPD/wangc_mini"

# 1. Self-lex bootstrap/lexer.wg
"$TMPD/lexer" bootstrap/lexer.wg --json | python3 -c 'import json,sys; d=json.load(sys.stdin); assert d["count"] > 1000 and d["tokens"][-1]["kind"] == "EOF"'

# 2. Byte-for-byte parity on hello.wg and fib.wg
for ex in hello fib; do
    "$TMPD/wangc_mini" "examples/$ex.wg" "-o=$TMPD/$ex.c"
    cc -O3 "$TMPD/$ex.c" -o "$TMPD/$ex"
    ./wangc run "examples/$ex.wg" > "$TMPD/${ex}_c.out"
    "$TMPD/$ex" > "$TMPD/${ex}_wg.out"
    diff -u "$TMPD/${ex}_c.out" "$TMPD/${ex}_wg.out"
done

echo "Self-hosting bootstrap verification passed (lexer + wangc_mini -> hello & fib)."
