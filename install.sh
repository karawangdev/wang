#!/bin/sh
set -eu

REPO_URL="${WANG_REPO_URL:-https://github.com/karawangdev/wang.git}"
PREFIX="${PREFIX:-$HOME/.local/bin}"
TMP_DIR="$(mktemp -d)"

cleanup() {
    rm -rf "$TMP_DIR"
}
trap cleanup EXIT

if ! command -v cc >/dev/null 2>&1; then
    echo "error: C compiler 'cc' not found in PATH" >&2
    exit 1
fi
if ! command -v git >/dev/null 2>&1; then
    echo "error: 'git' not found in PATH" >&2
    exit 1
fi

echo "Cloning Wang from $REPO_URL..."
git clone --depth 1 "$REPO_URL" "$TMP_DIR/wang" >/dev/null 2>&1

echo "Building wangc..."
make -C "$TMP_DIR/wang" CFLAGS="-O2 -Wall -Wextra" all >/dev/null

mkdir -p "$PREFIX"
cp "$TMP_DIR/wang/wangc" "$PREFIX/wangc"
chmod +x "$PREFIX/wangc"

echo "Installed: $PREFIX/wangc"
echo "Version: $("$PREFIX/wangc" --version)"

case ":$PATH:" in
    *":$PREFIX:"*) ;;
    *)
        echo "Note: add '$PREFIX' to your PATH to run 'wangc' directly."
        ;;
esac
