#!/bin/sh
# tests/tools_test.sh — Smoke & fail-closed regression gate for wang_fmt, wang_test, and wang_pkg
set -eu

WANGC="${1:-./wangc}"
TMPD="$(mktemp -d)"
trap 'rm -rf "$TMPD"' EXIT

build_tool() {
    src="$1"
    out="$2"
    "$WANGC" build --strip "$src" -o "$out"
    command -v codesign >/dev/null 2>&1 && codesign --force --sign - "$out" >/dev/null 2>&1 || true
}

FMT="$TMPD/wang_fmt"
WTEST="$TMPD/wang_test"
WPKG="$TMPD/wang_pkg"
build_tool tools/wang_fmt.wg "$FMT"
build_tool tools/wang_test.wg "$WTEST"
build_tool tools/wang_pkg.wg "$WPKG"

# 1. wang_fmt: --check clean, detect dirty, --diff, --write idempotent
"$FMT" --check std/math.wg std/rand.wg std/uuid.wg examples/wrand.wg | grep -q "OK: 4 file(s)"
cat <<'EOF' > "$TMPD/dirty.wg"
fn main() {
let x = 1   
if x == 1 {
print(x)
}
}
EOF
! "$FMT" --check "$TMPD/dirty.wg" >/dev/null 2>&1
"$FMT" --diff "$TMPD/dirty.wg" | grep -q "let x = 1"
"$FMT" --write "$TMPD/dirty.wg" >/dev/null
"$FMT" --check "$TMPD/dirty.wg" | grep -q "OK: 1 file(s)"
grep -q '^    let x = 1$' "$TMPD/dirty.wg"
grep -q '^        print(x)$' "$TMPD/dirty.wg"
printf 'fn s() {\nlet a = 1\n}\n' | "$FMT" --stdin | grep -q '^    let a = 1$'
# Idempotency check across all std/, compiler/, tools/, and apps/ .wg files
for sf in std/*.wg compiler/*.wg tools/*.wg apps/*.wg; do
    [ -f "$sf" ] || continue
    "$FMT" "$sf" > "$TMPD/f1.wg"
    "$FMT" "$TMPD/f1.wg" > "$TMPD/f2.wg"
    cmp "$TMPD/f1.wg" "$TMPD/f2.wg" || { echo "FAIL wang_fmt not idempotent: $sf" >&2; exit 1; }
done

# 2. wang_test: pass + --json + --filter + fail non-zero exit
mkdir -p "$TMPD/suite"
cat <<'EOF' > "$TMPD/suite/alpha_test.wg"
fn test_add() {
    assert(2 + 2 == 4, "math")
}
EOF
cat <<'EOF' > "$TMPD/suite/beta_test.wg"
fn test_fail() {
    assert(false, "boom")
}
EOF
cat <<'EOF' > "$TMPD/suite/gamma_test.wg"
fn main() {
    assert(3 * 3 == 9, "mul")
}
EOF
"$WTEST" "$TMPD/suite" --list --filter alpha | grep -q 'alpha_test.wg'
"$WTEST" "$TMPD/suite" --filter alpha --json | grep -q '"passed":1'
"$WTEST" "$TMPD/suite" --filter gamma --json | grep -q '"passed":1'
! "$WTEST" "$TMPD/suite" --filter beta >/dev/null 2>&1
BAIL_OUT="$("$WTEST" "$TMPD/suite" --bail --json || true)"
echo "$BAIL_OUT" | grep -q '"failed":1'
echo "$BAIL_OUT" | grep -q '"total":3'
! echo "$BAIL_OUT" | grep -q 'gamma_test.wg'

# 3. wang_pkg: init, add local silo, install, verify, fail-closed tamper check, tree, semver check
mkdir -p "$TMPD/silo" "$TMPD/app"
cat <<'EOF' > "$TMPD/silo/wang.toml"
[package]
name = "kopi"
version = "0.2.1"
EOF
cat <<'EOF' > "$TMPD/silo/lib.wg"
fn kopi_num() -> i64 {
    return 42
}
EOF
"$WPKG" init "$TMPD/app" >/dev/null
"$WPKG" audit "$TMPD/app" | grep -q "audit: OK"
"$WPKG" add kopi "$TMPD/silo" "$TMPD/app" --req "^0.2.0" >/dev/null
"$WPKG" install "$TMPD/app" >/dev/null
"$WPKG" verify "$TMPD/app" | grep -qi "ok\|verified\|pass"
"$WPKG" list "$TMPD/app" | grep -q "kopi"
"$WPKG" tree "$TMPD/app" | grep -q "kopi"
"$WPKG" check "0.2.1" "^0.2.0" >/dev/null
! "$WPKG" check "1.0.0" "^0.2.0" >/dev/null 2>&1
# Tamper installed silo copy -> verify MUST fail closed
printf '\n// tampered\n' >> "$TMPD/app/.wang/deps/kopi/lib.wg" 2>/dev/null || printf '\n// tampered\n' >> "$TMPD/silo/lib.wg"
! "$WPKG" verify "$TMPD/app" >/dev/null 2>&1
# Lockfile drift: dep declared in wang.toml missing from wang.lock -> verify MUST fail closed
printf 'teh = { path = "%s" }\n' "$TMPD/silo" >> "$TMPD/app/wang.toml"
! "$WPKG" verify "$TMPD/app" 2>&1 | grep -q "LOCKFILE DRIFT" && {
    "$WPKG" verify "$TMPD/app" >/dev/null 2>&1 && { echo "FAIL wang_pkg should reject lockfile drift" >&2; exit 1; } || true
}

echo "TOOLS_TEST_ALL_PASS"
