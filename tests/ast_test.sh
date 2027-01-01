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

# 6. Negative test: duplicate parameter name (A0305)
cat <<'EOF' > "$TMP/dupp.wg"
fn add(a: i64, a: i64) -> i64 { return a }
EOF
POUT="$("$WANG_IR" "$TMP/dupp.wg" --check-ast --json || true)"
echo "$POUT" | grep -q '"code":"A0305"' || { echo "FAIL expected A0305: $POUT" >&2; exit 1; }
echo "[PASS] negative A0305 duplicate parameter"

# 7. Negative test: break/continue outside loop (A0306)
cat <<'EOF' > "$TMP/brk.wg"
fn bad() -> void {
    break
}
EOF
BOUT="$("$WANG_IR" "$TMP/brk.wg" --check-ast --json || true)"
echo "$BOUT" | grep -q '"code":"A0306"' || { echo "FAIL expected A0306: $BOUT" >&2; exit 1; }
echo "[PASS] negative A0306 break outside loop"

# 8. Warning test: unreachable statement after return (A0402)
cat <<'EOF' > "$TMP/dead.wg"
fn dead() -> i64 {
    return 1
    let x = 2
}
EOF
WOUT="$("$WANG_IR" "$TMP/dead.wg" --check-ast --json)"
echo "$WOUT" | grep -q '"code":"A0402"' || { echo "FAIL expected A0402: $WOUT" >&2; exit 1; }
echo "[PASS] warning A0402 unreachable statement"

# 9. Negative test: user-defined function call arity mismatch (A0501)
cat <<'EOF' > "$TMP/arity.wg"
fn pair(a: i64, b: i64) -> i64 { return a + b }
fn main() -> i64 { return pair(1) }
EOF
AOUT="$("$WANG_IR" "$TMP/arity.wg" --check-ast --json || true)"
echo "$AOUT" | grep -q '"code":"A0501"' || { echo "FAIL expected A0501: $AOUT" >&2; exit 1; }
echo "[PASS] negative A0501 call arity mismatch"

# 10. Negative test: return type mismatch (A0502)
cat <<'EOF' > "$TMP/ret_ty.wg"
fn num() -> i64 {
    return "oops"
}
EOF
RTOUT="$("$WANG_IR" "$TMP/ret_ty.wg" --check-ast --json || true)"
echo "$RTOUT" | grep -q '"code":"A0502"' || { echo "FAIL expected A0502: $RTOUT" >&2; exit 1; }
echo "[PASS] negative A0502 return type mismatch"

# 11. --strict turns warning A0402 into non-zero exit
if "$WANG_IR" "$TMP/dead.wg" --check-ast --strict >/dev/null 2>&1; then
    echo "FAIL --strict should exit non-zero on A0402 warning" >&2
    exit 1
fi
echo "[PASS] --strict fails closed on warnings"

# 12. Real AST -> Linear IR lowering (--ast-ir) parity on fib & control flow
"$WANG_IR" examples/fib.wg --ast-ir -o "$TMP/fib_ast_ir" >/dev/null
command -v codesign >/dev/null 2>&1 && codesign --force --sign - "$TMP/fib_ast_ir" >/dev/null 2>&1 || true
test "$("$TMP/fib_ast_ir")" = "102334155" || { echo "FAIL --ast-ir fib" >&2; exit 1; }
cat <<'EOF' > "$TMP/cf_ast.wg"
fn sum_even(n: i64) -> i64 {
    var s: i64 = 0
    var i: i64 = 0
    while i < n {
        i += 1
        if (i % 2) != 0 { continue }
        s += i
    }
    s
}
fn main() -> i64 {
    print_num(sum_even(10))
    return 0
}
EOF
"$WANG_IR" "$TMP/cf_ast.wg" --ast-ir -o "$TMP/cf_ast_ir" >/dev/null
command -v codesign >/dev/null 2>&1 && codesign --force --sign - "$TMP/cf_ast_ir" >/dev/null 2>&1 || true
test "$("$TMP/cf_ast_ir")" = "30" || { echo "FAIL --ast-ir control flow" >&2; exit 1; }
echo "[PASS] --ast-ir lowering (AST -> Linear IR -> Opt -> ARM64)"

# 13. Negative test: call argument type mismatch (A0503) & expr type propagation
cat <<'EOF' > "$TMP/arg_ty.wg"
fn take_num(x: i64) -> i64 { return x + 1 }
fn main() -> i64 { return take_num("nope") }
EOF
ATOUT="$("$WANG_IR" "$TMP/arg_ty.wg" --check-ast --json || true)"
echo "$ATOUT" | grep -q '"code":"A0503"' || { echo "FAIL expected A0503: $ATOUT" >&2; exit 1; }
echo "[PASS] negative A0503 call arg type mismatch"

# 14. Negative test: immutable let reassignment (A0504)
cat <<'EOF' > "$TMP/mut_let.wg"
fn main() -> i64 {
    let x: i64 = 1
    x = 2
    return x
}
EOF
MLOUT="$("$WANG_IR" "$TMP/mut_let.wg" --check-ast --json || true)"
echo "$MLOUT" | grep -q '"code":"A0504"' || { echo "FAIL expected A0504: $MLOUT" >&2; exit 1; }
echo "[PASS] negative A0504 immutable let reassignment"

# 15. Propagated call return type mismatch (A0502)
cat <<'EOF' > "$TMP/prop_ret.wg"
fn greet() -> str { return "hi" }
fn bad() -> i64 { return greet() }
EOF
PROUT="$("$WANG_IR" "$TMP/prop_ret.wg" --check-ast --json || true)"
echo "$PROUT" | grep -q '"code":"A0502"' || { echo "FAIL expected propagated A0502: $PROUT" >&2; exit 1; }
echo "[PASS] negative A0502 propagated call return type mismatch"

echo "AST_TEST_ALL_PASS ($cnt files)"
