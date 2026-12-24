#!/bin/sh
# Reproducible 3-stage fixed-point self-hosting verification
# Stage 0: C wangc builds bootstrap/wangc_mini.wg -> wangc_s1
# Stage 1: wangc_s1 compiles bootstrap/wangc_mini.wg -> s2.c -> wangc_s2
# Stage 2: wangc_s2 compiles bootstrap/wangc_mini.wg -> s3.c
# Assert:  s2.c == s3.c (bit-identical fixed point!)
set -eu

TMPD=$(mktemp -d /tmp/wang_boot_XXXXXX)
trap 'rm -rf "$TMPD"' EXIT

# Build Stage-0 tools (legacy C frontend only needed for Stage-0 check)
if [ -x ./wangc_legacy ]; then
    WANGC0=./wangc_legacy
else
    WANGC0=./wangc
fi
"$WANGC0" build --strip bootstrap/lexer.wg -o "$TMPD/lexer"
"$WANGC0" build --strip bootstrap/wangc_mini.wg -o "$TMPD/wangc_s1"

# 1. Self-lex bootstrap/lexer.wg
"$TMPD/lexer" bootstrap/lexer.wg --json | python3 -c 'import json,sys; d=json.load(sys.stdin); assert d["count"] > 1000 and d["tokens"][-1]["kind"] == "EOF"'

# 2. Fixed-point self-hosting bootstrap: wangc_s1 -> s2.c -> wangc_s2 -> s3.c
"$TMPD/wangc_s1" emit-c bootstrap/wangc_mini.wg -o "$TMPD/s2.c"
cc -O3 "$TMPD/s2.c" -o "$TMPD/wangc_s2"
strip "$TMPD/wangc_s2"
"$TMPD/wangc_s2" emit-c bootstrap/wangc_mini.wg -o "$TMPD/s3.c"
diff -u "$TMPD/s2.c" "$TMPD/s3.c"

# 3. AI-friendly JSON CLI + self-hosted fmt checks on Stage-2 compiler
"$TMPD/wangc_s2" outline --json bootstrap/wangc_mini.wg | python3 -c 'import json,sys; d=json.load(sys.stdin); assert len(d["items"]) >= 20'
"$TMPD/wangc_s2" check --json examples/fib.wg | python3 -c 'import json,sys; d=json.load(sys.stdin); assert d["ok"] is True and d["errors"] == []'
"$TMPD/wangc_s2" fmt --check bootstrap/wangc_mini.wg

# 4. Byte-for-byte parity on hello.wg and fib.wg (Stage-2 vs C wangc)
for ex in hello fib; do
    "$TMPD/wangc_s2" emit-c "examples/$ex.wg" -o "$TMPD/$ex.c"
    cc -O3 "$TMPD/$ex.c" -o "$TMPD/$ex"
    "$WANGC0" run "examples/$ex.wg" > "$TMPD/${ex}_c.out"
    "$TMPD/$ex" > "$TMPD/${ex}_wg.out"
    diff -u "$TMPD/${ex}_c.out" "$TMPD/${ex}_wg.out"
done

# 5. Stage-2 feature parity: for..in, str_split/upper/lower/replace, map_inc/get_or, import, f-strings, test --json
cat << 'EOF' > "$TMPD/helper.wg"
fn add_two(a: i64, b: i64) -> i64 {
    return a + b
}
EOF

cat << 'EOF' > "$TMPD/feat.wg"
import "./helper.wg"

fn main() {
    var sum = 0
    for i in 0..5 {
        sum += i
    }
    assert(sum == 10, "for range")
    let parts = str_split("a,b,c", ",")
    var joined = ""
    for p in parts {
        joined += str_upper(p)
    }
    assert(joined == "ABC", "for arr + str_split + str_upper")
    assert(str_replace("hello wang", "wang", "kara") == "hello kara", "str_replace")
    assert(str_lower("KARAWANG") == "karawang", "str_lower")
    assert(str_to_i64("42") == 42, "str_to_i64")
    let tot = add_two(sum, 32)
    let msg = f"val={tot} tag={joined}"
    assert(msg == "val=42 tag=ABC", "import + fstr")
    let m = map_new()
    let _c1 = map_inc(m, "ok")
    let _c2 = map_inc(m, "ok")
    assert(map_get_or(m, "ok", 0) == 2 && map_get_or(m, "miss", 9) == 9, "map_inc/get_or")
    print(msg)
}
EOF
"$TMPD/wangc_s2" emit-c "$TMPD/feat.wg" -o "$TMPD/feat.c"
cc -O3 "$TMPD/feat.c" -o "$TMPD/feat"
"$WANGC0" run "$TMPD/feat.wg" > "$TMPD/feat_c.out"
"$TMPD/feat" > "$TMPD/feat_wg.out"
diff -u "$TMPD/feat_c.out" "$TMPD/feat_wg.out"

cat << 'EOF' > "$TMPD/unit_test.wg"
fn test_math() {
    assert(2 + 2 == 4, "math")
}

fn test_str() {
    let s = f"n={7}"
    assert(s == "n=7", "fstr")
}
EOF
"$TMPD/wangc_s2" test --json "$TMPD/unit_test.wg" | python3 -c 'import json,sys; d=json.load(sys.stdin); assert d["ok"] is True and d["passed"] == 2 and len(d["tests"]) == 2'

# 6. Stage-2 v3 parity: struct + impl methods + Type::new + enum + match (.Variant) + defer (LIFO)
cat << 'EOF' > "$TMPD/v3.wg"
struct Point {
    x: i64,
    y: i64,
}

impl Point {
    fn new(x: i64, y: i64) -> Point {
        return Point { x, y }
    }

    fn sum(self) -> i64 {
        return self.x + self.y
    }
}

enum State {
    Idle,
    Run,
    Done,
}

fn main() {
    defer print("defer_1")
    defer print("defer_2")
    let p = Point::new(19, 23)
    assert(p.sum() == 42, "impl method")
    let s = State::Run
    match s {
        .Idle => print("idle"),
        .Run => print("run_ok"),
        _ => print("other"),
    }
}
EOF
"$TMPD/wangc_s2" emit-c "$TMPD/v3.wg" -o "$TMPD/v3.c"
cc -O3 "$TMPD/v3.c" -o "$TMPD/v3"
"$WANGC0" run "$TMPD/v3.wg" > "$TMPD/v3_c.out"
"$TMPD/v3" > "$TMPD/v3_wg.out"
diff -u "$TMPD/v3_c.out" "$TMPD/v3_wg.out"

# 7. Stage-2 v4: tagged enum + if let .Ok(v) + doctor + init + seed.c bootstrap check
cat << 'EOF' > "$TMPD/v4.wg"
enum Res {
    Ok(i64),
    Err(str),
}

fn main() {
    let r = Res::Ok(42)
    if let .Ok(v) = r {
        assert(v == 42, "tagged enum if let")
        print_num(v)
    }
    let e = Res::Err("nope")
    if let .Err(msg) = e {
        assert(msg == "nope", "tagged enum err")
        print(msg)
    }
}
EOF
"$TMPD/wangc_s2" emit-c "$TMPD/v4.wg" -o "$TMPD/v4.c"
cc -O3 "$TMPD/v4.c" -o "$TMPD/v4"
"$WANGC0" run "$TMPD/v4.wg" > "$TMPD/v4_c.out"
"$TMPD/v4" > "$TMPD/v4_wg.out"
diff -u "$TMPD/v4_c.out" "$TMPD/v4_wg.out"

"$TMPD/wangc_s2" doctor | grep -q "\[ok\] cc found"
"$TMPD/wangc_s2" cache stats > /dev/null
"$TMPD/wangc_s2" init "$TMPD/newapp" > /dev/null
test -f "$TMPD/newapp/wang.toml" && test -f "$TMPD/newapp/src/main.wg" && test -f "$TMPD/newapp/tests/main_test.wg"

cat << 'EOF' > "$TMPD/v5.wg"
fn main() {
    let p = path_join("src", "main.wg")
    assert(p == "src/main.wg", "path_join")
    assert(path_base(p) == "main.wg", "path_base")
    assert(path_ext(p) == ".wg", "path_ext")
    assert(path_dir(p) == "src", "path_dir")
    assert(fs_size("bootstrap/seed.c") > 1000, "fs_size")
    let xs = sort_str(str_split("c,a,b", ","))
    assert(str_join(xs, ",") == "a,b,c", "sort_str")
    print("v5_ok")
}
EOF
"$TMPD/wangc_s2" emit-c "$TMPD/v5.wg" -o "$TMPD/v5.c"
cc -O3 "$TMPD/v5.c" -o "$TMPD/v5"
"$WANGC0" run "$TMPD/v5.wg" > "$TMPD/v5_c.out"
"$TMPD/v5" > "$TMPD/v5_wg.out"
diff -u "$TMPD/v5_c.out" "$TMPD/v5_wg.out"

if [ -f bootstrap/seed.c ]; then
    cc -O3 bootstrap/seed.c -o "$TMPD/wangc_seed"
    "$TMPD/wangc_seed" emit-c bootstrap/wangc_mini.wg -o "$TMPD/seed_check.c"
    diff -u bootstrap/seed.c "$TMPD/seed_check.c"
    "$TMPD/wangc_seed" build --strip examples/wgrep.wg -o "$TMPD/wgrep_pure"
    "$TMPD/wgrep_pure" wg_str_sub bootstrap | grep -q "wg_str_sub"
    "$TMPD/wangc_seed" lsp | grep -q "documentSymbolProvider"
fi

echo "Fixed-point self-hosting verification passed (lexer + s2.c==s3.c==seed.c + fmt + AI JSON + wgrep + lsp + full parity)."
