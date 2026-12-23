#!/bin/sh
set -eu

echo "[1/28] wangc --version..."
./wangc --version | grep -q "wangc 1.4.0"

echo "[2/28] wangc doctor..."
./wangc doctor | grep -q "cc"

echo "[3/28] wangc check entry examples..."
for f in examples/hello.wg examples/ansi_cli.wg examples/wgrep.wg examples/wcount.wg examples/wfind.wg examples/fib.wg examples/typed_demo.wg examples/v08_demo.wg examples/v09_demo.wg examples/v10_demo.wg examples/wcsv.wg; do
    ./wangc check "$f" | grep -q "OK:"
done

echo "[4/28] wangc run examples/hello.wg..."
./wangc run examples/hello.wg | grep -q "Answer verified."

echo "[5/28] wangc run examples/ansi_cli.wg (\\x1b ANSI escape)..."
./wangc run examples/ansi_cli.wg | grep -q "OK"

echo "[6/28] wangc build & run examples/wgrep.wg (file & recursive dir)..."
./wangc build examples/wgrep.wg -o wgrep
./wgrep "Answer" examples/hello.wg | grep -q "Answer verified."
./wgrep "ANSI" examples | grep -q "ansi_cli.wg"
rm -f wgrep

echo "[7/28] wangc build & run examples/wcount.wg..."
./wangc build examples/wcount.wg -o wcount
./wcount examples/hello.wg | grep -q "^12 "
rm -f wcount

echo "[8/28] wangc build & run examples/wfind.wg..."
./wangc build examples/wfind.wg -o wfind
./wfind examples | grep -q "examples/hello.wg"
rm -f wfind

echo "[9/28] wangc build examples/fib.wg..."
./wangc build examples/fib.wg -o fib
test -x fib
rm -f fib

echo "[10/28] wangc run examples/typed_demo.wg..."
OUT=$(./wangc run examples/typed_demo.wg)
echo "$OUT" | grep -q "Hello, Wang!"
echo "$OUT" | grep -q "17.5"
echo "$OUT" | grep -q "^30$"
echo "$OUT" | grep -q "^true$"

echo "[11/28] wangc run examples/v08_demo.wg..."
OUT8=$(./wangc run examples/v08_demo.wg)
echo "$OUT8" | grep -q "^10$"
echo "$OUT8" | grep -q "^95$"
echo "$OUT8" | grep -q "^4$"
echo "$OUT8" | grep -q "^15$"
echo "$OUT8" | grep -q "^halo$"
echo "$OUT8" | grep -q "^wang-v0.8$"
echo "$OUT8" | grep -q "^true$"

echo "[12/28] wangc run examples/v09_demo.wg (enum, match, str_split, str+)..."
OUT9=$(./wangc run examples/v09_demo.wg)
echo "$OUT9" | grep -q "^status=OK$"
echo "$OUT9" | grep -q "^3$"
echo "$OUT9" | grep -q "^item: beta$"

echo "[13/28] wangc test examples/v09_test.wg..."
./wangc test examples/v09_test.wg | grep -q "3/3 tests passed!"

echo "[14/28] wangc run examples/v10_demo.wg (fs_read, str_sub, i64_to_str, f64_to_str)..."
OUT10=$(./wangc run examples/v10_demo.wg)
echo "$OUT10" | grep -q "^parts=3$"
echo "$OUT10" | grep -q "^pi=3.14$"
echo "$OUT10" | grep -q "^Wang$"

echo "[15/28] wangc init + wang.toml zero-arg check/run/test..."
rm -rf /tmp/wang_proj_test
./wangc init /tmp/wang_proj_test | grep -q "Initialized"
WANGC="$(pwd)/wangc"
(cd /tmp/wang_proj_test && "$WANGC" check | grep -q "OK: src/main.wg")
(cd /tmp/wang_proj_test && "$WANGC" run | grep -q "Hello, Wang!")
(cd /tmp/wang_proj_test && "$WANGC" test tests/main_test.wg | grep -q "1/1 tests passed!")
rm -rf /tmp/wang_proj_test

echo "[16/28] wangc fmt (--check & in-place)..."
printf 'fn main() {\nprint("hi")\n}\n' > /tmp/wang_unfmt.wg
if ./wangc fmt --check /tmp/wang_unfmt.wg 2>/dev/null; then
    echo "expected fmt --check to fail on unformatted file"
    exit 1
fi
./wangc fmt /tmp/wang_unfmt.wg | grep -q "Formatted:"
./wangc fmt --check /tmp/wang_unfmt.wg
rm -f /tmp/wang_unfmt.wg

echo "[17/28] Testing W0102 & W0201 diagnostics..."
printf 'fn main() {\n    print("\\xZZ")\n}\n' > /tmp/wang_bad_esc.wg
./wangc check /tmp/wang_bad_esc.wg 2>&1 | grep -q "W0102"
printf 'fn main() {\n    print("oops")\n' > /tmp/wang_bad_brace.wg
./wangc check /tmp/wang_bad_brace.wg 2>&1 | grep -q "W0201"
rm -f /tmp/wang_bad_esc.wg /tmp/wang_bad_brace.wg

echo "[18/28] Testing W0301-W0304 diagnostics..."
printf 'fn main() {\n    let x: i64 = "nope"\n}\n' > /tmp/wang_t1.wg
./wangc check /tmp/wang_t1.wg 2>&1 | grep -q "W0301"
printf 'fn main() {\n    print(missing_var)\n}\n' > /tmp/wang_t2.wg
./wangc check /tmp/wang_t2.wg 2>&1 | grep -q "W0302"
printf 'fn add(a: i64, b: i64) -> i64 { return a + b }\nfn main() { print(add(1)) }\n' > /tmp/wang_t3.wg
./wangc check /tmp/wang_t3.wg 2>&1 | grep -q "W0303"
printf 'fn main() {\n    let x = 1\n    x = 2\n}\n' > /tmp/wang_t4.wg
./wangc check /tmp/wang_t4.wg 2>&1 | grep -q "W0304"
printf 'fn main() {\n    break\n}\n' > /tmp/wang_t5.wg
./wangc check /tmp/wang_t5.wg 2>&1 | grep -q "W0304"
printf 'fn main() {\n    let xs = [1, 2]\n    push(xs, 3)\n}\n' > /tmp/wang_t6.wg
./wangc check /tmp/wang_t6.wg 2>&1 | grep -q "W0304"
rm -f /tmp/wang_t1.wg /tmp/wang_t2.wg /tmp/wang_t3.wg /tmp/wang_t4.wg /tmp/wang_t5.wg /tmp/wang_t6.wg

echo "[19/28] Testing W0305 non-exhaustive match diagnostic..."
printf 'enum E { A, B }\nfn main() {\n    let x = E::A\n    match x { E::A => print("a") }\n}\n' > /tmp/wang_t7.wg
./wangc check /tmp/wang_t7.wg 2>&1 | grep -q "W0305"
rm -f /tmp/wang_t7.wg

echo "[20/28] Testing W0202 missing import diagnostic..."
printf 'import "./no_such_module.wg"\nfn main() {}\n' > /tmp/wang_bad_imp.wg
./wangc check /tmp/wang_bad_imp.wg 2>&1 | grep -q "W0202"
rm -f /tmp/wang_bad_imp.wg

echo "[21/28] Checking wangc fmt --check on all examples/*.wg..."
for f in examples/*.wg; do
    ./wangc fmt --check "$f"
done

echo "[22/28] wangc test examples/v11_test.wg (map, parse, json, time, proc_run)..."
./wangc test examples/v11_test.wg | grep -q "4/4 tests passed!"

echo "[23/28] wangc run examples/wcsv.wg (pure-Wang CSV aggregator)..."
OUTCSV=$(./wangc run examples/wcsv.wg)
echo "$OUTCSV" | grep -q "^items=3$"
echo "$OUTCSV" | grep -q '"kopi":35000'
echo "$OUTCSV" | grep -q '"teh":18000'

echo "[24/28] Testing W0306 missing return diagnostic..."
printf 'fn maybe(x: i64) -> i64 {\n    if x > 0 {\n        return 1\n    }\n}\nfn main() {}\n' > /tmp/wang_ret.wg
./wangc check /tmp/wang_ret.wg 2>&1 | grep -q "W0306"
rm -f /tmp/wang_ret.wg

echo "[25/28] Testing exhaustive if/else & match return passes..."
printf 'enum E { A, B }\nfn f(e: E) -> i64 {\n    match e {\n        E::A => return 1,\n        E::B => return 2,\n    }\n}\nfn main() { print(f(E::B)) }\n' > /tmp/wang_ret_ok.wg
./wangc run /tmp/wang_ret_ok.wg | grep -q "^2$"
rm -f /tmp/wang_ret_ok.wg

echo "[26/28] Testing wangc fmt ignores braces inside /* ... */ block comments..."
printf 'fn main() {\n    /* {\n    fake brace\n    */\n    print("ok")\n}\n' > /tmp/wang_bc.wg
./wangc fmt --check /tmp/wang_bc.wg
rm -f /tmp/wang_bc.wg

echo "[27/28] wangc test examples/v14_test.wg (inference, pure fs_count_lines, JSON, parse, proc_exec)..."
./wangc test examples/v14_test.wg | grep -q "5/5 tests passed!"

echo "[28/28] Verifying pure fs_count_lines has no stdout side effect..."
printf 'fn main() {\n    let n = fs_count_lines("examples/hello.wg")\n    assert(n == 12, "bad count")\n}\n' > /tmp/wang_pure.wg
test -z "$(./wangc run /tmp/wang_pure.wg)"
rm -f /tmp/wang_pure.wg

echo "All 28 Wang v1.4.0 smoke tests passed!"
