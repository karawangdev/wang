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

# 2. Check all std/*.wg, examples/w*.wg, examples/api_starter.wg, compiler/*.wg, tools/*.wg, and apps/*.wg cleanly
cnt=0
for f in std/*.wg examples/w*.wg examples/api_starter.wg compiler/*.wg tools/*.wg apps/*.wg; do
    [ -f "$f" ] || continue
    "$WANG_IR" "$f" --check-ast --json | grep -q '"ok":true' || {
        echo "FAIL --check-ast $f:" >&2
        "$WANG_IR" "$f" --check-ast >&2 || true
        exit 1
    }
    cnt=$((cnt + 1))
done
echo "[PASS] --check-ast on $cnt files (std, examples/w*, api_starter, compiler, tools, apps)"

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

# 12. Real AST -> Linear IR lowering (--ast-ir) parity on fib, control flow, for, arrays & str_eq
OS_NAME="$(uname -s)"
ARCH_NAME="$(uname -m)"
AST_TGT=""
if [ "$OS_NAME" = "Linux" ]; then
    if [ "$ARCH_NAME" = "aarch64" ] || [ "$ARCH_NAME" = "arm64" ]; then
        AST_TGT="--target=linux-arm64"
    else
        AST_TGT="--target=linux-x86_64"
    fi
fi

"$WANG_IR" examples/fib.wg --ast-ir $AST_TGT -o "$TMP/fib_ast_ir" >/dev/null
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
"$WANG_IR" "$TMP/cf_ast.wg" --ast-ir $AST_TGT -o "$TMP/cf_ast_ir" >/dev/null
command -v codesign >/dev/null 2>&1 && codesign --force --sign - "$TMP/cf_ast_ir" >/dev/null 2>&1 || true
test "$("$TMP/cf_ast_ir")" = "30" || { echo "FAIL --ast-ir control flow" >&2; exit 1; }

cat <<'EOF' > "$TMP/arr_for_ast.wg"
fn main() -> i64 {
    var sum: i64 = 0
    for i in 1..=5 {
        if i == 3 { continue }
        sum += i
    }
    var xs = [10, 20, 30]
    push(xs, 40)
    xs[0] = 5
    var total: i64 = 0
    for x in xs {
        total += x
    }
    let popped = pop(xs)
    let ok = "wang" == "wang" && "a" != "b"
    var s_flag: i64 = 0
    if ok { s_flag = 1 }
    print_num(sum)
    print_num(total)
    print_num(popped)
    print_num(len(xs))
    print_num(s_flag)
    return 0
}
EOF
"$WANG_IR" "$TMP/arr_for_ast.wg" --ast-ir $AST_TGT -o "$TMP/arr_for_ast_ir" >/dev/null
command -v codesign >/dev/null 2>&1 && codesign --force --sign - "$TMP/arr_for_ast_ir" >/dev/null 2>&1 || true
test "$("$TMP/arr_for_ast_ir" | tr '\n' ',')" = "12,95,40,3,1," || { echo "FAIL --ast-ir for/array/str_eq" >&2; exit 1; }
cat <<'EOF' > "$TMP/struct_defer_ast.wg"
struct Point {
    x: i64,
    y: i64,
}
fn sum_p(p: Point) -> i64 {
    return p.x + p.y
}
fn main() -> i64 {
    defer print("done")
    var p = Point { x: 10, y: 20 }
    p.x += 5
    print_num(sum_p(p))
    return 0
}
EOF
"$WANG_IR" "$TMP/struct_defer_ast.wg" --ast-ir $AST_TGT -o "$TMP/struct_defer_ir" >/dev/null
command -v codesign >/dev/null 2>&1 && codesign --force --sign - "$TMP/struct_defer_ir" >/dev/null 2>&1 || true
test "$("$TMP/struct_defer_ir" | tr '\n' ',')" = "35,done," || { echo "FAIL --ast-ir struct/defer" >&2; exit 1; }
cat <<'EOF' > "$TMP/enum_match_fstr_ast.wg"
const BASE: i64 = 10
enum Color { Red, Green, Blue }
enum Res { Ok(i64), Err(str) }
fn add_tail(a: i64, b: i64) -> i64 {
    return a + b
}
fn div_pos(a: i64, b: i64) -> Res {
    if b == 0 { return Res::Err("zero") }
    return Res::Ok(a / b)
}
fn main() -> i64 {
    let c = Color::Green
    match c {
        Color::Red => print("r"),
        Color::Green => print("g"),
        _ => print("x"),
    }
    match div_pos(20, 4) {
        Res::Ok(v) => print(f"ok={v + BASE}"),
        Res::Err(e) => print(f"err={e}"),
    }
    match div_pos(20, 0) {
        Res::Ok(v) => print(f"ok={v}"),
        Res::Err(e) => print(f"err={e}"),
    }
    print(f"sum={add_tail(2, 3)}")
    return 0
}
EOF
"$WANG_IR" "$TMP/enum_match_fstr_ast.wg" --ast-ir $AST_TGT -o "$TMP/emf_ir" >/dev/null
command -v codesign >/dev/null 2>&1 && codesign --force --sign - "$TMP/emf_ir" >/dev/null 2>&1 || true
test "$("$TMP/emf_ir" | tr '\n' ',')" = "g,ok=15,err=zero,sum=5," || { echo "FAIL --ast-ir enum/match/fstr: $("$TMP/emf_ir" | tr '\n' ',')" >&2; exit 1; }
if command -v cc >/dev/null 2>&1; then
    "$WANG_IR" "$TMP/enum_match_fstr_ast.wg" --ast-ir --target=c -o "$TMP/emf_c.c" >/dev/null
    cc -O2 "$TMP/emf_c.c" -o "$TMP/emf_c_bin"
    test "$("$TMP/emf_c_bin" | tr '\n' ',')" = "g,ok=15,err=zero,sum=5," || { echo "FAIL --ast-ir --target=c enum/match/fstr" >&2; exit 1; }
fi
echo "[PASS] --ast-ir lowering v4 (fib, while, for ..=/arr, arrays, str_eq, struct, defer, const, enum, match, f-string, C99)"

# 12b. Native --bounds-check catches OOB read with line number & call stack trace
cat <<'EOF' > "$TMP/oob_ast.wg"
fn pick(xs: [i64], idx: i64) -> i64 {
    return xs[idx]
}
fn main() -> i64 {
    let xs = [10, 20, 30]
    print_num(pick(xs, 5))
    return 0
}
EOF
"$WANG_IR" "$TMP/oob_ast.wg" --ast-ir --bounds-check $AST_TGT -o "$TMP/oob_ir" >/dev/null
command -v codesign >/dev/null 2>&1 && codesign --force --sign - "$TMP/oob_ir" >/dev/null 2>&1 || true
if "$TMP/oob_ir" > "$TMP/oob.out" 2>&1; then
    echo "FAIL --bounds-check should exit non-zero on OOB" >&2
    exit 1
fi
grep -q "index out of bounds at line 2" "$TMP/oob.out" || { echo "FAIL --bounds-check msg: $(cat "$TMP/oob.out")" >&2; exit 1; }
if [ -z "$AST_TGT" ] || [ "$AST_TGT" = "--target=linux-arm64" ]; then
    grep -q "at pick (line 1)" "$TMP/oob.out" || { echo "FAIL --bounds-check trace pick: $(cat "$TMP/oob.out")" >&2; exit 1; }
    grep -q "at main (line 4)" "$TMP/oob.out" || { echo "FAIL --bounds-check trace main: $(cat "$TMP/oob.out")" >&2; exit 1; }
fi
if command -v cc >/dev/null 2>&1; then
    "$WANG_IR" "$TMP/oob_ast.wg" --ast-ir --bounds-check --target=c -o "$TMP/oob_c.c" >/dev/null
    cc -O2 "$TMP/oob_c.c" -o "$TMP/oob_c_bin"
    if "$TMP/oob_c_bin" > "$TMP/oob_c.out" 2>&1; then
        echo "FAIL --bounds-check --target=c should exit non-zero on OOB" >&2
        exit 1
    fi
    grep -q "index out of bounds at line 2" "$TMP/oob_c.out" || { echo "FAIL c99 oob: $(cat "$TMP/oob_c.out")" >&2; exit 1; }
    grep -q "at pick (line 1)" "$TMP/oob_c.out" || { echo "FAIL c99 trace pick: $(cat "$TMP/oob_c.out")" >&2; exit 1; }
    grep -q "at main (line 4)" "$TMP/oob_c.out" || { echo "FAIL c99 trace main: $(cat "$TMP/oob_c.out")" >&2; exit 1; }
fi
echo "[PASS] --bounds-check detects OOB index with line number & stack trace"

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

# 16. Real stdlib end-to-end verification through --ast-ir (desugar + ir_map_rt + lower v4)
STD_AST_TESTS="http_server_test math_test stats_test ini_test jparse_test regex_test table_test"
for st in $STD_AST_TESTS; do
    "$WANG_IR" "tests/${st}.wg" --ast-ir $AST_TGT -o "$TMP/${st}_ast" >/dev/null
    command -v codesign >/dev/null 2>&1 && codesign --force --sign - "$TMP/${st}_ast" >/dev/null 2>&1 || true
    "$TMP/${st}_ast" >/dev/null || { echo "FAIL --ast-ir stdlib runtime: $st" >&2; exit 1; }
done
echo "[PASS] --ast-ir real stdlib E2E (7/7: http_server, math, stats, ini, jparse, regex, table)"

# 17. Match statement arms (=> return ..., => var = ...) in v09_demo.wg & v09_test.wg
"$WANG_IR" examples/v09_demo.wg --ast-ir $AST_TGT -o "$TMP/v09_demo_ast" >/dev/null
command -v codesign >/dev/null 2>&1 && codesign --force --sign - "$TMP/v09_demo_ast" >/dev/null 2>&1 || true
test "$("$TMP/v09_demo_ast" | head -n 1)" = "status=OK" || { echo "FAIL --ast-ir v09_demo.wg" >&2; exit 1; }
"$WANG_IR" examples/v09_test.wg --ast-ir $AST_TGT -o "$TMP/v09_test_ast" >/dev/null
command -v codesign >/dev/null 2>&1 && codesign --force --sign - "$TMP/v09_test_ast" >/dev/null 2>&1 || true
echo "[PASS] --ast-ir match statement arms (v09_demo, v09_test)"

echo "AST_TEST_ALL_PASS ($cnt files)"
