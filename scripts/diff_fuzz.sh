#!/bin/sh
# scripts/diff_fuzz.sh — Cross-backend differential fuzzer for Wang!
# Generates deterministic randomized pure-Wang programs and asserts bit-for-bit
# identical output across:
#   1. wangc (-O3 C99)
#   2. wang_ir (ARM64 zero-cc, optimized)
#   3. wang_ir (ARM64 zero-cc, --no-opt)
#   4. wang_ir (WebAssembly via Node.js, if node is installed)
set -eu

WANGC="${1:-./wangc}"
COUNT="${2:-60}"
SEED="${3:-20270101}"
TMP="$(mktemp -d /tmp/wg_dfuzz_XXXXXX)"
trap 'rm -rf "$TMP"' EXIT

WANG_IR="$TMP/wang_ir"
"$WANGC" build --strip tools/wang_ir.wg -o "$WANG_IR" >/dev/null
command -v codesign >/dev/null 2>&1 && codesign --force --sign - "$WANG_IR" >/dev/null 2>&1 || true

python3 - "$WANGC" "$WANG_IR" "$TMP" "$COUNT" "$SEED" <<'PY'
import os, random, shutil, subprocess, sys, time

WANGC, WANG_IR, TMP, COUNT, SEED = sys.argv[1], sys.argv[2], sys.argv[3], int(sys.argv[4]), int(sys.argv[5])
HAS_NODE = shutil.which("node") is not None
HAS_CODESIGN = shutil.which("codesign") is not None
rng = random.Random(SEED)

def gen_expr(vars_pool, depth=0):
    if depth >= 3 or (depth >= 1 and rng.random() < 0.45):
        if vars_pool and rng.random() < 0.65:
            return rng.choice(vars_pool)
        return str(rng.randint(-19, 37))
    op = rng.choice(["+", "-", "*", "&", "|", "^", ">>", "<<"])
    if op in (">>", "<<"):
        return f"(({gen_expr(vars_pool, depth + 1)}) {op} {rng.randint(0, 5)})"
    if op == "*":
        return f"(({gen_expr(vars_pool, depth + 1)}) * {rng.randint(-7, 11)})"
    return f"(({gen_expr(vars_pool, depth + 1)}) {op} ({gen_expr(vars_pool, depth + 1)}))"

def gen_program(idx):
    # Mix of arithmetic, bitwise, branches, bounded while loops, break/continue, and helper calls
    c0, c1, c2 = rng.randint(1, 13), rng.randint(2, 17), rng.randint(1, 9)
    lim = rng.randint(4, 14)
    br_cmp = rng.choice(["<", "<=", ">", ">=", "==", "!="])
    br_k = rng.randint(-10, 20)
    e1 = gen_expr(["a", "b"])
    e2 = gen_expr(["acc", "i", "a"])
    e3 = gen_expr(["x", "y"])
    div_k = rng.randint(2, 9)
    # Keep values masked/bounded so signed 64-bit overflow never causes C UB vs wrapping diff
    return f"""fn helper(x: i64, y: i64) -> i64 {{
    let t = ({e3}) & 65535
    if t {br_cmp} {br_k} {{
        return (t + x * {c0}) & 65535
    }}
    return (t - y + {c1}) & 65535
}}

fn main() -> i64 {{
    var a: i64 = {rng.randint(1, 30)}
    var b: i64 = {rng.randint(1, 25)}
    var acc: i64 = ({e1}) & 65535
    var i: i64 = 0
    while i < {lim} {{
        if i == {rng.randint(1, max(1, lim - 1))} {{
            i = i + 1
            continue
        }}
        let v = ({e2}) & 65535
        acc = (acc + helper(v, i + {c2})) & 65535
        acc = (acc + (v / {div_k}) - (v % {div_k})) & 65535
        if acc > 50000 {{
            acc = (acc ^ 12345) & 65535
            break
        }}
        a = (a + i) & 255
        b = (b ^ a) & 255
        i = i + 1
    }}
    print_num(acc)
    print_num(a)
    print_num(b)
    return 0
}}
"""

def run_wasm(path):
    js = """
const fs = require('fs');
const bytes = fs.readFileSync(process.argv[1]);
let mem;
WebAssembly.instantiate(bytes, { env: {
  print_i64: v => console.log(v.toString()),
  print_str: (p, l) => console.log(new TextDecoder().decode(new Uint8Array(mem.buffer, p, l))),
  exit: c => process.exit(Number(c)),
}}).then(({ instance }) => {
  mem = instance.exports.memory;
  const rc = instance.exports.main();
  if (rc !== 0n) process.exit(Number(rc));
});
"""
    r = subprocess.run(["node", "-e", js, path], capture_output=True, text=True, timeout=5)
    return r.returncode, r.stdout.strip(), r.stderr.strip()

t0 = time.time()
mismatches = 0
tested = 0
for idx in range(COUNT):
    src = gen_program(idx)
    wg = os.path.join(TMP, f"f_{idx}.wg")
    open(wg, "w").write(src)

    b_wc = os.path.join(TMP, f"f_{idx}_wc")
    b_ir = os.path.join(TMP, f"f_{idx}_ir")
    b_no = os.path.join(TMP, f"f_{idx}_no")
    b_wm = os.path.join(TMP, f"f_{idx}.wasm")

    results = {}

    r_b = subprocess.run([WANGC, "build", wg, "-o", b_wc], capture_output=True, text=True)
    if r_b.returncode != 0:
        print(f"[SKIP] #{idx} wangc build failed: {r_b.stderr.strip()[:120]}")
        continue
    r_ir = subprocess.run([WANG_IR, wg, "-o", b_ir], capture_output=True, text=True)
    r_no = subprocess.run([WANG_IR, wg, "--no-opt", "-o", b_no], capture_output=True, text=True)
    if r_ir.returncode != 0 or r_no.returncode != 0:
        repro = "/tmp/wang_fuzz_repro.wg"
        open(repro, "w").write(src)
        print(f"FAIL #{idx}: wang_ir compile error! Saved {repro}\nopt={r_ir.stderr}\nnoopt={r_no.stderr}", file=sys.stderr)
        sys.exit(1)

    if HAS_CODESIGN:
        subprocess.run(["codesign", "--force", "-s", "-", b_wc, b_ir, b_no], capture_output=True)

    for label, binp in [("wangc", b_wc), ("arm64_opt", b_ir), ("arm64_noopt", b_no)]:
        rr = subprocess.run([binp], capture_output=True, text=True, timeout=5)
        results[label] = (rr.returncode, rr.stdout.strip())

    if HAS_NODE:
        rw = subprocess.run([WANG_IR, wg, "--target=wasm", "-o", b_wm], capture_output=True, text=True)
        if rw.returncode != 0:
            repro = "/tmp/wang_fuzz_repro.wg"
            open(repro, "w").write(src)
            print(f"FAIL #{idx}: WASM compile error! Saved {repro}\n{rw.stderr}", file=sys.stderr)
            sys.exit(1)
        rc_w, out_w, err_w = run_wasm(b_wm)
        results["wasm"] = (rc_w, out_w)

    vals = set(results.values())
    if len(vals) != 1:
        repro = "/tmp/wang_fuzz_repro.wg"
        open(repro, "w").write(src)
        print(f"MISMATCH #{idx}! Saved reproducer to {repro}", file=sys.stderr)
        for k, v in results.items():
            print(f"  {k:12s}: rc={v[0]} out={v[1]!r}", file=sys.stderr)
        mismatches += 1
        sys.exit(1)
    tested += 1

    # Keep /tmp tidy
    for p in (wg, b_wc, b_ir, b_no, b_wm):
        if os.path.exists(p):
            os.remove(p)

dt = time.time() - t0
backends = "wangc, arm64_opt, arm64_noopt" + (", wasm" if HAS_NODE else "")
print(f"DIFF_FUZZ_PASS ({tested}/{COUNT} random programs x [{backends}] in {dt:.1f}s, seed={SEED}, 0 mismatches!)")
PY