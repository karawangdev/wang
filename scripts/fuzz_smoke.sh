#!/bin/sh
# Minimal robustness / fuzz smoke harness for wangc (check, fmt, lsp)
set -eu

TMPD=$(mktemp -d /tmp/wang_fuzz_XXXXXX)
trap 'rm -rf "$TMPD"' EXIT

check_no_crash() {
    name="$1"
    file="$2"
    set +e
    ./wangc check --json "$file" >/dev/null 2>&1
    rc=$?
    set -e
    if [ "$rc" -ge 128 ]; then
        echo "FAIL: wangc check crashed (rc=$rc) on $name"
        exit 1
    fi
    set +e
    ./wangc fmt --stdout "$file" >/dev/null 2>&1
    rc=$?
    set -e
    if [ "$rc" -ge 128 ]; then
        echo "FAIL: wangc fmt crashed (rc=$rc) on $name"
        exit 1
    fi
}

printf '' > "$TMPD/empty.wg"
printf 'fn main() { let s = "unterminated\n' > "$TMPD/unterm_str.wg"
printf 'fn main() { /* unterminated comment\n' > "$TMPD/unterm_cmt.wg"
printf 'fn main() { let s = "\\xZZ"; }\n' > "$TMPD/bad_hex.wg"
python3 -c 'print("fn main() { " + "{" * 80 + "}" * 80 + " }")' > "$TMPD/deep_braces.wg"
printf 'fn main() { match x { .A => 1, .B => }\n' > "$TMPD/broken_match.wg"
printf 'struct A { x: i64\nimpl A { fn f(self) -> { return\n' > "$TMPD/broken_impl.wg"
printf 'fn main() { let x = (((((1 + 2; }\n' > "$TMPD/bad_parens.wg"

for f in "$TMPD"/*.wg; do
    check_no_crash "$(basename "$f")" "$f"
done

# Malformed JSON-RPC frames to wangc lsp
set +e
printf 'Content-Length: 5\r\n\r\n{bad}' | ./wangc lsp >/dev/null 2>&1
rc=$?
set -e
if [ "$rc" -ge 128 ]; then
    echo "FAIL: wangc lsp crashed (rc=$rc) on malformed JSON"
    exit 1
fi

set +e
printf 'Content-Length: 999999\r\n\r\n{}' | ./wangc lsp >/dev/null 2>&1
rc=$?
set -e
if [ "$rc" -ge 128 ]; then
    echo "FAIL: wangc lsp crashed (rc=$rc) on truncated frame"
    exit 1
fi

echo "Fuzz smoke harness passed (zero crashes)."
