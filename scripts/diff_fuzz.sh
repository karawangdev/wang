#!/bin/sh
# scripts/diff_fuzz.sh — Cross-backend & cross-frontend differential fuzzer v2!
# Generates deterministic randomized pure-Wang programs across 3 families:
#   - Family 0: i64 arithmetic, bitwise, shift, while/break/continue, helper calls
#   - Family 1: bounded recursion + nested while loops + multi-return branches
#   - Family 2: AST->IR (--ast-ir) frontend parity vs token-stream parser.wg
# Asserts bit-for-bit identical output across:
#   wangc (-O3 C99), arm64_opt, arm64_noopt, wasm (if node), and ast_ir (Family 2).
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

def gen_family0():
    c0, c1, c2 = rng.randint(1, 13), rng.randint(2, 17), rng.randint(1, 9)
    lim = rng.randint(4, 14)
    br_cmp = rng.choice(["<", "<=", ">", ">=", "==", "!="])
    br_k = rng.randint(-10, 20)
    e1 = gen_expr(["a", "b"])
    e2 = gen_expr(["acc", "i", "a"])
    e3 = gen_expr(["x", "y"])
    div_k = rng.randint(2, 9)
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
""", False

def gen_family1():
    n = rng.randint(5, 11)
    k = rng.randint(2, 6)
    a0 = rng.randint(12, 49)
    b0 = rng.randint(7, 29)
    rows = rng.randint(3, 6)
    cols = rng.randint(3, 6)
    return f"""fn rec(n: i64, m: i64) -> i64 {{
    if n <= 0 {{ return m & 65535 }}
    if (n & 1) == 0 {{
        return rec(n - 1, (m * 3 + {k}) & 65535)
    }}
    return rec(n - 1, (m ^ (n * 17)) & 65535)
}}

fn gcd(a: i64, b: i64) -> i64 {{
    if b == 0 {{ return a }}
    return gcd(b, a % b)
}}

fn main() -> i64 {{
    var total: i64 = rec({n}, {k})
    var r: i64 = 0
    while r < {rows} {{
        var c: i64 = 0
        while c < {cols} {{
            let x = (r * {cols} + c + {k}) & 255
            if (x % 3) == 0 {{
                total = (total + x * 5) & 65535
            }} else {{
                total = (total ^ x) & 65535
            }}
            c = c + 1
        }}
        r = r + 1
    }}
    let g = gcd({a0}, {b0})
    print_num(total)
    print_num(g)
    return 0
}}
""", False

def gen_family2():
    # Clean subset guaranteed supported by compiler/lower.wg (--ast-ir)
    lim = rng.randint(4, 12)
    step = rng.randint(1, 5)
    mul = rng.randint(2, 7)
    modk = rng.randint(2, 5)
    return f"""fn mix(a: i64, b: i64) -> i64 {{
    if a > b && (a % {modk}) == 0 {{
        return (a * {mul} - b) & 65535
    }}
    return (a + b * {step}) & 65535
}}

fn main() -> i64 {{
    var i: i64 = 0
    var acc: i64 = {rng.randint(1, 19)}
    while i < {lim} {{
        if i == {rng.randint(1, max(1, lim - 1))} {{
            i = i + 1
            continue
        }}
        acc = (acc + mix(i + {step}, acc & 31)) & 65535
        i = i + 1
    }}
    print_num(acc)
    return 0
}}
""", True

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
tested = 0
ast_ir_tested = 0
for idx in range(COUNT):
    fam = idx % 3
    if fam == 0:
        src, check_ast_ir = gen_family0()
    elif fam == 1:
        src, check_ast_ir = gen_family1()
    else:
        src, check_ast_ir = gen_family2()
    wg = os.path.join(TMP, f"f_{idx}.wg")
    open(wg, "w").write(src)

    b_wc = os.path.join(TMP, f"f_{idx}_wc")
    b_ir = os.path.join(TMP, f"f_{idx}_ir")
    b_no = os.path.join(TMP, f"f_{idx}_no")
    b_ai = os.path.join(TMP, f"f_{idx}_ai")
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

    sign_list = [b_wc, b_ir, b_no]
    if check_ast_ir:
        r_ai = subprocess.run([WANG_IR, wg, "--ast-ir", "-o", b_ai], capture_output=True, text=True)
        if r_ai.returncode != 0:
            repro = "/tmp/wang_fuzz_repro.wg"
            open(repro, "w").write(src)
            print(f"FAIL #{idx}: --ast-ir compile error! Saved {repro}\n{r_ai.stderr}", file=sys.stderr)
            sys.exit(1)
        sign_list.append(b_ai)

    if HAS_CODESIGN:
        subprocess.run(["codesign", "--force", "-s", "-", *sign_list], capture_output=True)

    run_list = [("wangc", b_wc), ("arm64_opt", b_ir), ("arm64_noopt", b_no)]
    if check_ast_ir:
        run_list.append(("ast_ir", b_ai))
        ast_ir_tested += 1
    for label, binp in run_list:
        rr = subprocess.run([binp], capture_output=True, text=True, timeout=5)
        results[label] = (rr.returncode, rr.stdout.strip())

    if HAS_NODE:
        rw = subprocess.run([WANG_IR, wg, "--target=wasm", "-o", b_wm], capture_output=True, text=True)
        if rw.returncode != 0:
            repro = "/tmp/wang_fuzz_repro.wg"
            open(repro, "w").write(src)
            print(f"FAIL #{idx}: WASM compile error! Saved {repro}\n{rw.stderr}", file=sys.stderr)
            sys.exit(1)
        rc_w, out_w, _ = run_wasm(b_wm)
        results["wasm"] = (rc_w, out_w)

    if len(set(results.values())) != 1:
        repro = "/tmp/wang_fuzz_repro.wg"
        open(repro, "w").write(src)
        print(f"MISMATCH #{idx} (family={fam})! Saved reproducer to {repro}", file=sys.stderr)
        for k, v in results.items():
            print(f"  {k:12s}: rc={v[0]} out={v[1]!r}", file=sys.stderr)
        sys.exit(1)
    tested += 1

    for p in (wg, b_wc, b_ir, b_no, b_ai, b_wm):
        if os.path.exists(p):
            os.remove(p)

dt = time.time() - t0
backends = "wangc, arm64_opt, arm64_noopt, ast_ir" + (", wasm" if HAS_NODE else "")
print(f"DIFF_FUZZ_PASS ({tested}/{COUNT} programs, {ast_ir_tested} via --ast-ir, [{backends}] in {dt:.1f}s, seed={SEED}, 0 mismatches!)")
PY
