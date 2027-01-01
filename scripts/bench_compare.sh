#!/bin/sh
# scripts/bench_compare.sh — Transparent reproducible benchmark comparing:
# wangc (C99 -O3), wang_ir (zero-cc ARM64), cc -O3, Node.js, and Python 3.
set -eu

WANGC="${1:-./wangc}"
TMP="$(mktemp -d /tmp/wg_bench_XXXXXX)"
trap 'rm -rf "$TMP"' EXIT

# Build wang_ir if needed
"$WANGC" build --strip tools/wang_ir.wg -o "$TMP/wang_ir" >/dev/null
command -v codesign >/dev/null 2>&1 && codesign --force --sign - "$TMP/wang_ir" >/dev/null 2>&1 || true

# fib(40)
cat <<'EOF' > "$TMP/fib40.wg"
fn fib(n: i64) -> i64 {
    if n <= 1 { return n }
    return fib(n - 1) + fib(n - 2)
}
fn main() -> i64 {
    print_num(fib(40))
    return 0
}
EOF

cat <<'EOF' > "$TMP/fib40.c"
#include <stdio.h>
long long fib(long long n) { return n <= 1 ? n : fib(n - 1) + fib(n - 2); }
int main(void) { printf("%lld\n", fib(40)); return 0; }
EOF

cat <<'EOF' > "$TMP/fib40.js"
function fib(n) { return n <= 1 ? n : fib(n - 1) + fib(n - 2); }
console.log(fib(40));
EOF

cat <<'EOF' > "$TMP/fib40.py"
def fib(n): return n if n <= 1 else fib(n - 1) + fib(n - 2)
print(fib(40))
EOF

"$WANGC" build --strip "$TMP/fib40.wg" -o "$TMP/fib_wc" >/dev/null
"$TMP/wang_ir" "$TMP/fib40.wg" --no-ctfe --no-auto-memo --no-self-inline -o "$TMP/fib_ir" >/dev/null
cc -O3 "$TMP/fib40.c" -o "$TMP/fib_c"
command -v codesign >/dev/null 2>&1 && codesign --force --sign - "$TMP/fib_wc" "$TMP/fib_ir" "$TMP/fib_c" >/dev/null 2>&1 || true

# Also measure hello binary size
"$WANGC" build --strip examples/hello.wg -o "$TMP/hello_wc" >/dev/null
"$TMP/wang_ir" examples/hello.wg -o "$TMP/hello_ir" >/dev/null
cat <<'EOF' > "$TMP/hello.c"
#include <stdio.h>
int main(void) { puts("Hello"); return 0; }
EOF
cc -O3 "$TMP/hello.c" -o "$TMP/hello_c" && strip "$TMP/hello_c" 2>/dev/null || true

time_cmd() {
    python3 -c 'import subprocess, sys, time; t0=time.perf_counter(); out=subprocess.check_output(sys.argv[1:]).decode().strip(); dt=(time.perf_counter()-t0)*1000; print(f"{dt:.1f}\t{out}")' "$@"
}

echo "Host: $(uname -s) $(uname -m) | $(date -u '+%Y-%m-%d %H:%M UTC')"
echo "=== fib(40) recursive (unmemoized, ms) ==="
printf "wangc (-O3 C99):        %s ms\n" "$(time_cmd "$TMP/fib_wc" | cut -f1)"
printf "wang_ir (ARM64 raw):    %s ms\n" "$(time_cmd "$TMP/fib_ir" | cut -f1)"
printf "cc -O3 (C):             %s ms\n" "$(time_cmd "$TMP/fib_c" | cut -f1)"
command -v node >/dev/null 2>&1 && printf "node (%s):        %s ms\n" "$(node -v)" "$(time_cmd node "$TMP/fib40.js" | cut -f1)"
command -v python3 >/dev/null 2>&1 && printf "python3:                %s ms\n" "$(time_cmd python3 "$TMP/fib40.py" | cut -f1)"
echo "=== hello binary size (bytes, stripped) ==="
printf "wangc hello:            %s B\n" "$(wc -c < "$TMP/hello_wc" | tr -d ' ')"
printf "wang_ir hello (ARM64):  %s B\n" "$(wc -c < "$TMP/hello_ir" | tr -d ' ')"
printf "cc -O3 hello (C):       %s B\n" "$(wc -c < "$TMP/hello_c" | tr -d ' ')"
