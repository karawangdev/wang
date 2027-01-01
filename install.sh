#!/bin/sh
set -eu

REPO="${WANG_REPO:-karawangdev/wang}"
REPO_URL="${WANG_REPO_URL:-https://github.com/${REPO}.git}"
PREFIX="${PREFIX:-$HOME/.local/bin}"
TMP_DIR="$(mktemp -d)"

cleanup() {
    rm -rf "$TMP_DIR"
}
trap cleanup EXIT

detect_target() {
    os="$(uname -s)"
    arch="$(uname -m)"
    case "${os}:${arch}" in
        Darwin:arm64) echo "darwin-arm64" ;;
        Linux:x86_64) echo "linux-x86_64" ;;
        *) echo "" ;;
    esac
}

sha256_file() {
    if command -v sha256sum >/dev/null 2>&1; then
        sha256sum "$1" | awk '{print $1}'
    elif command -v shasum >/dev/null 2>&1; then
        shasum -a 256 "$1" | awk '{print $1}'
    else
        echo ""
    fi
}

install_prebuilt() {
    target="$(detect_target)"
    [ -n "$target" ] || return 1
    command -v curl >/dev/null 2>&1 || return 1
    command -v tar >/dev/null 2>&1 || return 1

    tag="${WANG_VERSION:-}"
    if [ -z "$tag" ]; then
        tag="$(curl -fsSL "https://api.github.com/repos/${REPO}/releases/latest" 2>/dev/null | sed -n 's/.*"tag_name":[[:space:]]*"\([^"]*\)".*/\1/p' | head -n 1 || true)"
    fi
    [ -n "$tag" ] || return 1

    tar_name="wang-${tag}-${target}.tar.gz"
    base_url="https://github.com/${REPO}/releases/download/${tag}"
    echo "Downloading prebuilt Wang ${tag} (${target})..."
    curl -fsSL "${base_url}/${tar_name}" -o "$TMP_DIR/${tar_name}" || return 1
    curl -fsSL "${base_url}/SHA256SUMS" -o "$TMP_DIR/SHA256SUMS" || return 1

    want="$(grep " ${tar_name}\$" "$TMP_DIR/SHA256SUMS" | awk '{print $1}' | head -n 1 || true)"
    got="$(sha256_file "$TMP_DIR/${tar_name}")"
    if [ -z "$want" ] || [ -z "$got" ] || [ "$want" != "$got" ]; then
        echo "warning: checksum verification failed for ${tar_name}, falling back to source build" >&2
        return 1
    fi

    tar -C "$TMP_DIR" -xzf "$TMP_DIR/${tar_name}" || return 1
    bin_dir="$TMP_DIR/wang-${target}/bin"
    [ -x "$bin_dir/wangc" ] || return 1
    mkdir -p "$PREFIX"
    for b in wang wangc wang_ir wang_lsp wang_fmt wang_pkg wang_test; do
        if [ -f "$bin_dir/$b" ]; then
            cp "$bin_dir/$b" "$PREFIX/$b"
            chmod +x "$PREFIX/$b"
        fi
    done
    echo "Installed verified prebuilt toolchain to $PREFIX"
    return 0
}

if [ "${WANG_FROM_SOURCE:-0}" != "1" ] && install_prebuilt; then
    echo "Version: $("$PREFIX/wangc" --version)"
else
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
    make -C "$TMP_DIR/wang" all >/dev/null

    mkdir -p "$PREFIX"
    cp "$TMP_DIR/wang/wangc" "$PREFIX/wangc"
    chmod +x "$PREFIX/wangc"

    echo "Installed: $PREFIX/wangc"
    echo "Version: $("$PREFIX/wangc" --version)"
fi

case ":$PATH:" in
    *":$PREFIX:"*) ;;
    *)
        echo "Note: add '$PREFIX' to your PATH to run 'wangc' directly."
        ;;
esac
