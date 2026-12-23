#!/bin/sh
set -eu

echo "[1/5] wangc --version..."
./wangc --version | grep -q "wangc 0.1.0"

echo "[2/5] wangc doctor..."
./wangc doctor | grep -q "cc"

echo "[3/5] wangc check examples/hello.wg & ansi_cli.wg..."
./wangc check examples/hello.wg | grep -q "OK:"
./wangc check examples/ansi_cli.wg | grep -q "OK:"

echo "[4/5] wangc run examples/hello.wg..."
./wangc run examples/hello.wg | grep -q "Answer verified."

echo "[5/5] wangc run examples/ansi_cli.wg (\\x1b ANSI escape)..."
./wangc run examples/ansi_cli.wg | grep -q "OK"

echo "All 5 Wang v0.1 smoke tests passed!"
