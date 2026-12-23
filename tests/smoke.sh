#!/bin/sh
set -eu

echo "[1/7] wangc --version..."
./wangc --version | grep -q "wangc 0.4.0"

echo "[2/6] wangc doctor..."
./wangc doctor | grep -q "cc"

echo "[3/6] wangc check examples/*.wg..."
./wangc check examples/hello.wg | grep -q "OK:"
./wangc check examples/ansi_cli.wg | grep -q "OK:"
./wangc check examples/wgrep.wg | grep -q "OK:"

echo "[4/6] wangc run examples/hello.wg..."
./wangc run examples/hello.wg | grep -q "Answer verified."

echo "[5/6] wangc run examples/ansi_cli.wg (\\x1b ANSI escape)..."
./wangc run examples/ansi_cli.wg | grep -q "OK"

echo "[6/7] wangc build & run examples/wgrep.wg (file)..."
./wangc build examples/wgrep.wg -o wgrep
./wgrep "Answer" examples/hello.wg | grep -q "Answer verified."

echo "[7/7] wgrep recursive directory search..."
./wgrep "ANSI" examples | grep -q "ansi_cli.wg"
rm -f wgrep

echo "All 7 Wang v0.3 smoke tests passed!"
