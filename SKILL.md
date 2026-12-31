---
name: wang-lang
description: Write, check, format, test, and build Wang (.wg) programs efficiently with minimal tokens using wangc v0.1.163.
---

# Wang (.wg) Coding Skill

Read `llms.txt` if you need the full built-in list. Follow this compact loop to minimize tokens and round-trips.

## 1-Turn Agent Workflow
0. Inspect cheaply with `wangc outline [--json] [--symbol <name>] entry.wg` (signatures + file/line, no bodies).
1. Write minimal `.wg` code (prefer inference, `f"n={x}"` interpolation, `+=`/`-=`/`*=`/`/=`/`%=`, `for x in arr`, `str_join`, pure `fs_read_lines`/`fs_find_files`/`fs_count_lines`).
2. Verify with structured diagnostics:
   ```sh
   wangc check --json path/to/file.wg
   ```
   Output:
   - Pass (exit 0): `{"ok":true,"file":"...","diagnostics":[]}`
   - Fail (exit 1): `{"ok":false,"file":"...","diagnostics":[{"code":"W0301","file":"...","line":4,"col":9,"message":"..."}]}`
3. Fix strictly by `code` + `line` + `col` (see table below).
4. Format and run tests:
   ```sh
   wangc fmt path/to/file.wg && wangc test --json path/to/test.wg
   ```

## Common Fix Map
- `W0102` — valid escapes are `\n \t \r \\ \" \0 \xNN` (2 hex digits).
- `W0103` — remove invalid char or close `/* ... */`.
- `W0201` — check braces/parens; struct literals cannot sit directly after `if`/`while`/`for`/`match` headers.
- `W0202` — fix relative `import "./file.wg"` path.
- `W0301` — match declared types; convert explicitly with `i64_to_str`, `f64_to_str`, `str_to_i64`, `str_to_f64`.
- `W0302` — define missing var/fn/struct/enum/variant or add `fn main()`.
- `W0303` — check arity, duplicate name, or tagged-enum payload constructor/binding.
- `W0304` — change `let` to `var` before `=`, `+=`, `-=`, `*=`, `/=`, or `push()`; keep `break`/`continue` inside loops.
- `W0305` — cover every enum variant in `match` or add `_ => ...`.
- `W0306` — add `return` on every branch (or change return type to `void`).

## Safety & Gotchas
- **Prefer `proc_exec(["cmd", "arg"])`** over `proc_run("cmd arg")` (no shell injection).
- **Prefer pure queries**: `fs_count_lines(path)` and `fs_find_files(dir)` return data with no stdout side effect.
- **Bounds checking is automatic**: `arr[i]` exits cleanly on negative or out-of-range index.
- **Validate numeric input** with `str_is_i64(s)` / `str_is_f64(s)` before `str_to_i64(s)` / `str_to_f64(s)`.
- **No implicit int->str**: prefer `f"n={n}"` (or `i64_to_str(n)` with `+`/`+=`).
- **Tagged enums, `match` expressions, `if let`, `defer` & `?`**: `enum Res { Ok(T), Err(str) }` — bind payloads in `match` / `if let` (`if let Opt::Some(v) = o { ... }`), use `match` as an expression, propagate errors with `?`, and clean up resources LIFO with `defer fs_remove(tmp)` (runs on block exit, `break`, `continue`, `return`, and `?`; `return`/`break`/`continue`/`?` escaping `defer` are `W0304`).
- **`impl` methods**: `impl User { fn create(...) -> User { ... } fn label(self) -> str { ... } }` — call via `User::create(...)` and `u.label()`. Works on both `struct` and `enum` (zero runtime overhead).
- **Single-binary CLI helpers**: `embed_file("path")` embeds text assets (no NUL bytes); `embed_bytes("path")` embeds binary bytes (`[i64]`, NUL-safe); `eprint(x)` stderr; `read_line()` stdin; `sleep_ms(ms)`; `proc_status([str])` exit code; `fs_temp_path(prefix)`; `|>` pipe operator.
- **CLI toolkit (v2.3–2.4)**: `arg_has`/`arg_val`/`args_pos`, `is_tty_stdout`/`is_tty_stdin`, `read_all_stdin`, `term_width`, `env_set`, `fs_home`, `fs_read_bytes`/`fs_write_bytes`, `sort_str`/`sort_i64`, `path_join`/`dir`/`base`/`ext`, `fs_cwd`, `fs_size`, `glob_match`, `build --strip`, `wangc lsp`.
- **Token-saving idioms**: `if cond { a } else { b }` expressions, `map` type alias, `json_quote(s)`, `str_byte(s, i)` (zero-alloc ASCII byte read), `str_repeat`/`str_pad_left`/`str_pad_right`, `proc_last_code()`, open slices `s[a..]`/`s[..b]`, struct shorthand `User { name, age }`, `.Variant` in `match`/`if let`, implicit return on trailing expr/`match`/`if`, `map_inc(m, k)`/`map_get_or(m, k, def)`, `str_contains(s, sub)`. Note: with `args_pos()` use `--flag=val` form.
- **Tests**: functions named `fn test_*()` run automatically via `wangc test [--json] file.wg`; `--json` runs all tests even after an assertion failure.
- **Runtime safety**: array bounds checking, `i64` division/modulo-by-zero checks, and an automatic bump arena (`wg_arena_free` at exit) are enabled automatically.
- **Formatting**: run `wangc fmt --check .` (supports directories recursively) before committing.

## Minimal Test Template
```wang
fn test_basic() {
    var acc = 10
    acc += 5
    acc *= 2
    assert(acc == 30, "compound assign")
}
```
