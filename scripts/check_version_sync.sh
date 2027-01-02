#!/bin/sh
# scripts/check_version_sync.sh — Ensures zero version drift across Wang repo.
set -eu

VER="$(tr -d ' \t\r\n' < VERSION)"
[ -n "$VER" ] || { echo "FAIL: VERSION is empty" >&2; exit 1; }

check_has() {
    file="$1"
    pat="$2"
    if ! grep -qF "$pat" "$file"; then
        echo "VERSION DRIFT: expected '$pat' in $file (VERSION=$VER)" >&2
        exit 1
    fi
}

check_has bootstrap/wangc_mini.wg "wangc $VER (pure-Wang self-hosted)"
check_has bootstrap/verify.sh "wangc $VER"
check_has tools/wang.wg "wang $VER — Unified Wang CLI"
check_has tools/wang.wg "wang $VER (unified CLI)"
check_has tools/wang_lsp.wg "\\\"version\\\":\\\"$VER\\\""
check_has llms.txt "v$VER"
check_has SKILL.md "v$VER"
check_has docs/stability.md "v$VER"
check_has docs/support-matrix.md "v$VER"
check_has docs/architecture.md "v$VER"

echo "VERSION_SYNC_OK ($VER)"
