#!/bin/sh
# scripts/check_c99_parity.sh — Verify compiler/backend_c99.wg covers portable __rt_* symbols.
set -eu

missing=0
tmp_used="$(mktemp /tmp/wg_rt_used_XXXXXX)"
tmp_c99="$(mktemp /tmp/wg_rt_c99_XXXXXX)"
trap 'rm -f "$tmp_used" "$tmp_c99"' EXIT

grep -oE '__rt_[a-zA-Z0-9_]+' compiler/parser.wg compiler/lower.wg | cut -d: -f2 | sort -u > "$tmp_used"
grep -oE 'wg_fn___rt_[a-zA-Z0-9_]+' compiler/backend_c99.wg | sed 's/^wg_fn_//' | sort -u > "$tmp_c99"

while IFS= read -r sym; do
    [ -n "$sym" ] || continue
    [ "$sym" = "__rt_jit_exec_arm64" ] && continue
    if ! grep -qxF "$sym" "$tmp_c99"; then
        echo "MISSING in backend_c99.wg: $sym" >&2
        missing=$((missing + 1))
    fi
done < "$tmp_used"

if [ "$missing" -ne 0 ]; then
    echo "C99_PARITY_FAIL ($missing missing)" >&2
    exit 1
fi
echo "C99_PARITY_OK ($(wc -l < "$tmp_c99" | tr -d ' ') runtime helpers)"
