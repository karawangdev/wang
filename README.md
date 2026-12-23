# Wang (`.wg`)

A clean, offline-first, general-purpose systems & CLI programming language with a real **lexer -> parser -> AST -> type checker -> C99** compiler (`wangc v0.9.0`).

## Features (`v0.9.0`)

- **Real Compiler Pipeline** — Lexer, parser, AST, and static type checker (`i64`, `f64`, `bool`, `str`, `void`, `struct`, `enum`, `[T]` arrays) with diagnostics `W0102`–`W0305`.
- **Exhaustive `enum` & `match`** — `enum Status { Ok, Warn, Err }`, `Status::Ok`, `match s { ... _ => ... }`, rejecting missing variants with `W0305`.
- **Modules & Data Structures** — `import "./mod.wg"` (canonical dedup, circular-import safe), `struct` literals/mutation, and dynamic `[T]` arrays with `len()`, `push()`, indexing, and `arr[i] = v`.
- **Control Flow & Built-in Test Runner** — `let` vs `var` immutability checks, typed functions with forward calls, `if / else if / else`, `while`, `for i in a..b`, `for x in arr`, `break`, `continue`, polymorphic `print()`, `assert()`, and `wangc test <file.wg>`.
- **String & CLI Stdlib** — `str + str` concatenation, `str_split`, `str_trim`, `str_replace`, `str_starts_with`, `str_ends_with`, `str_contains`, `str_len`, `args_count`, `arg`, `env_get`, `fs_exists`, `fs_is_dir`, `fs_write`, `fs_append`, `fs_count_lines` (`mmap` + `memchr` + `madvise`), `fs_find_dir` (`dirent d_type` + 64 KB buffer), and thread-safe `wgrep_file`/`wgrep_dir`/`wgrep_auto` (8-thread `pthread`, batch dequeue, binary skip, per-thread output buffer).
- **Single C99 Native Backend** — selective runtime emission with `\xNN`/`\x1b` ANSI escapes supported from day one.

## Quick Start

```bash
make                                  # builds ./wangc (v0.9.0)
make test                             # runs all 17 smoke tests

./wangc doctor                        # check local toolchain
./wangc check examples/v09_demo.wg    # lex, parse, resolve imports & type-check
./wangc run examples/v09_demo.wg      # run enum, match, str_split, str+
./wangc test examples/v09_test.wg     # run unit tests (no fn main needed)
./wangc run examples/v08_demo.wg      # run struct, array, for-in, str helpers
./wangc emit-c examples/v09_demo.wg   # inspect generated C99
./wangc build examples/wgrep.wg -o wgrep
```

## Diagnostics

| Code | Meaning |
| :--- | :--- |
| `W0102` | Invalid string literal or `\xNN` escape sequence |
| `W0103` | Unexpected character / unterminated block comment |
| `W0201` | Syntax / parse error |
| `W0202` | Cannot resolve imported module |
| `W0301` | Type mismatch |
| `W0302` | Undefined variable / function / struct / enum / variant / missing `main` |
| `W0303` | Duplicate declaration or wrong argument count |
| `W0304` | Reassignment / `push()` to immutable `let`, or `break`/`continue` outside loop |
| `W0305` | Non-exhaustive `match` on enum (missing variant or `_`) |

## License

MIT — see [LICENSE](LICENSE).
