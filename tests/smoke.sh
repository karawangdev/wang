#!/bin/sh
set -eu

echo "[1/12] wangc --version..."
./wangc --version | grep -q "wangc 0.7.0"

echo "[2/12] wangc doctor..."
./wangc doctor | grep -q "cc"

echo "[3/12] wangc check all examples/*.wg..."
for f in examples/*.wg; do
    ./wangc check "$f" | grep -q "OK:"
done

echo "[4/12] wangc run examples/hello.wg..."
./wangc run examples/hello.wg | grep -q "Answer verified."

echo "[5/12] wangc run examples/ansi_cli.wg (\\x1b ANSI escape)..."
./wangc run examples/ansi_cli.wg | grep -q "OK"

echo "[6/12] wangc build & run examples/wgrep.wg (file & recursive dir)..."
./wangc build examples/wgrep.wg -o wgrep
./wgrep "Answer" examples/hello.wg | grep -q "Answer verified."
./wgrep "ANSI" examples | grep -q "ansi_cli.wg"
rm -f wgrep

echo "[7/12] wangc build & run examples/wcount.wg..."
./wangc build examples/wcount.wg -o wcount
./wcount examples/hello.wg | grep -q "^12 "
rm -f wcount

echo "[8/12] wangc build & run examples/wfind.wg..."
./wangc build examples/wfind.wg -o wfind
./wfind examples | grep -q "examples/hello.wg"
rm -f wfind

echo "[9/12] wangc build examples/fib.wg..."
./wangc build examples/fib.wg -o fib
test -x fib
rm -f fib

echo "[10/12] wangc run examples/typed_demo.wg (typed fn, f64, bool, str, else-if, break/continue)..."
OUT=$(./wangc run examples/typed_demo.wg)
echo "$OUT" | grep -q "Hello, Wang!"
echo "$OUT" | grep -q "17.5"
echo "$OUT" | grep -q "^30$"
echo "$OUT" | grep -q "^true$"

echo "[11/12] Testing W0102 & W0201 lexer/parser diagnostics..."
printf 'fn main() {\n    print("\\xZZ")\n}\n' > /tmp/wang_bad_esc.wg
./wangc check /tmp/wang_bad_esc.wg 2>&1 | grep -q "W0102"
printf 'fn main() {\n    print("oops")\n' > /tmp/wang_bad_brace.wg
./wangc check /tmp/wang_bad_brace.wg 2>&1 | grep -q "W0201"
rm -f /tmp/wang_bad_esc.wg /tmp/wang_bad_brace.wg

echo "[12/12] Testing W0301-W0304 type-checker diagnostics..."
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
rm -f /tmp/wang_t1.wg /tmp/wang_t2.wg /tmp/wang_t3.wg /tmp/wang_t4.wg /tmp/wang_t5.wg

echo "All 12 Wang v0.7 smoke tests passed!"
