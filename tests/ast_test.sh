#!/bin/sh
# tests/ast_test.sh — Structured AST & static checker tests (compiler/ast.wg + compiler/typeck.wg).
set -eu

WANG_IR="${1:-}"
if [ -z "$WANG_IR" ]; then
    WANG_IR="$(mktemp /tmp/wang_ir_ast_XXXXXX)"
    ./wangc build --strip tools/wang_ir.wg -o "$WANG_IR"
    command -v codesign >/dev/null 2>&1 && codesign --force --sign - "$WANG_IR" >/dev/null 2>&1 || true
    CLEAN_BIN=1
else
    CLEAN_BIN=0
fi

TMP="$(mktemp -d /tmp/wg_ast_XXXXXX)"
trap 'rm -rf "$TMP"; [ "$CLEAN_BIN" = "1" ] && rm -f "$WANG_IR"' EXIT

# 1. Dump AST (human + JSON)
"$WANG_IR" examples/fib.wg --dump-ast | grep -q "Fn fib" || { echo "FAIL --dump-ast fib" >&2; exit 1; }
"$WANG_IR" examples/fib.wg --dump-ast-json | grep -q '"kind":"Program"' || { echo "FAIL --dump-ast-json" >&2; exit 1; }
echo "[PASS] --dump-ast & --dump-ast-json"

# 2. Check all std/*.wg, examples/w*.wg, and compiler/*.wg cleanly
cnt=0
for f in std/*.wg examples/w*.wg compiler/*.wg; do
    [ -f "$f" ] || continue
    "$WANG_IR" "$f" --check-ast --json | grep -q '"ok":true' || {
        echo "FAIL --check-ast $f:" >&2
        "$WANG_IR" "$f" --check-ast >&2 || true
        exit 1
    }
    cnt=$((cnt + 1))
done
echo "[PASS] --check-ast on $cnt files (std/*.wg, examples/w*.wg, compiler/*.wg)"

# 3. Negative test: duplicate function (A0303)
cat <<'EOF' > "$TMP/dup.wg"
fn foo() -> i64 { return 1 }
fn foo() -> i64 { return 2 }
EOF
DOUT="$("$WANG_IR" "$TMP/dup.wg" --check-ast --json || true)"
echo "$DOUT" | grep -q '"code":"A0303"' || { echo "FAIL expected A0303: $DOUT" >&2; exit 1; }
echo "[PASS] negative A0303 duplicate function"

# 4. Negative test: missing return path (A0401)
cat <<'EOF' > "$TMP/noret.wg"
fn broken(x: i64) -> i64 {
    if x > 0 {
        return 1
    }
}
EOF
NOUT="$("$WANG_IR" "$TMP/noret.wg" --check-ast --json || true)"
echo "$NOUT" | grep -q '"code":"A0401"' || { echo "FAIL expected A0401: $NOUT" >&2; exit 1; }
echo "[PASS] negative A0401 missing return path"

# 5. Positive test: implicit tail return & full if/else return
cat <<'EOF' > "$TMP/ok_ret.wg"
fn tail(x: i64) -> i64 {
    let y = x + 1
    y
}
fn branch(x: i64) -> i64 {
    if x > 0 {
        return 1
    } else {
        return 0
    }
}
EOF
"$WANG_IR" "$TMP/ok_ret.wg" --check-ast --json | grep -q '"ok":true' || { echo "FAIL ok_ret" >&2; exit 1; }
echo "[PASS] positive implicit tail & full if/else return"

echo "AST_TEST_ALL_PASS ($cnt files)"
