#!/bin/sh
set -eu

echo "[1/10] wangc --version..."
./wangc --version | grep -q "wangc 0.6.0"

echo "[2/10] wangc doctor..."
./wangc doctor | grep -q "cc"

echo "[3/10] wangc check all examples/*.wg..."
for f in examples/*.wg; do
    ./wangc check "$f" | grep -q "OK:"
done

echo "[4/10] wangc run examples/hello.wg..."
./wangc run examples/hello.wg | grep -q "Answer verified."

echo "[5/10] wangc run examples/ansi_cli.wg (\\x1b ANSI escape)..."
./wangc run examples/ansi_cli.wg | grep -q "OK"

echo "[6/10] wangc build & run examples/wgrep.wg (file & recursive dir)..."
./wangc build examples/wgrep.wg -o wgrep
./wgrep "Answer" examples/hello.wg | grep -q "Answer verified."
./wgrep "ANSI" examples | grep -q "ansi_cli.wg"
rm -f wgrep

echo "[7/10] wangc build & run examples/wcount.wg..."
./wangc build examples/wcount.wg -o wcount
./wcount examples/hello.wg | grep -q "^12 "
rm -f wcount

echo "[8/10] wangc build & run examples/wfind.wg..."
./wangc build examples/wfind.wg -o wfind
./wfind examples | grep -q "examples/hello.wg"
rm -f wfind

echo "[9/10] wangc build examples/fib.wg..."
./wangc build examples/fib.wg -o fib
test -x fib
rm -f fib

echo "[10/10] Testing W0102 & W0201 diagnostics..."
printf 'fn main() {\n    print("\\xZZ")\n}\n' > /tmp/wang_bad_esc.wg
./wangc check /tmp/wang_bad_esc.wg 2>&1 | grep -q "W0102"
printf 'fn main() {\n    print("oops")\n' > /tmp/wang_bad_brace.wg
./wangc check /tmp/wang_bad_brace.wg 2>&1 | grep -q "W0201"
rm -f /tmp/wang_bad_esc.wg /tmp/wang_bad_brace.wg

echo "All 10 Wang v0.6 smoke tests passed!"
