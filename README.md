# Wang (`.wg`)

A clean, offline-first, general-purpose systems & CLI programming language with a real **lexer -> parser -> AST -> type checker -> C99** compiler (`wangc v0.8.0`).

## Features (`v0.8.0`)

- **Real Compiler Pipeline** — Lexer, parser, AST, and static type checker (`i64`, `f64`, `bool`, `str`, `void`, `struct`, `[T]` arrays) with diagnostics `W0102`–`W0304`.
- **Modules & Data Structures** — `import "./mod.wg"` (canonical dedup, circular-import safe), `struct` declarations/literals/field assignment, and dynamic `[T]` arrays with `len()`, `push()`, indexing, and `arr[i] = v`.
- **Control Flow & Safety** — `let` (immutable) vs `var` (mutable) enforced on variables, fields, and `push()`; typed functions with forward calls; `if / else if / else`, `while`, `for i in a..b`, `for x in arr`, `break`, `continue`, polymorphic `print()`, and string equality (`==` / `!=`).
- **Built-in String & CLI Stdlib** — `args_count`, `arg`, `env_get`, `fs_exists`, `fs_is_dir`, `fs_write`, `fs_append`, `str_contains`, `str_len`, `str_starts_with`, `str_ends_with`, `str_trim`, `str_replace`, `fs_count_lines` (`mmap` + `memchr` + `madvise`), `fs_find_dir` (`dirent d_type` + 64 KB buffer), and thread-safe `wgrep_file`/`wgrep_dir`/`wgrep_auto` (8-thread `pthread`, batch dequeue, binary skip, per-thread output buffer).
- **Single C99 Native Backend** — zero split between a limited native mode and a heavy runtime; selective runtime emission links only what your program calls, with `\xNN`/`\x1b` ANSI escapes supported from day one.

## Quick Start

```bash
make                                  # builds ./wangc (v0.8.0)
make test                             # runs all 14 smoke tests

./wangc doctor                        # check local toolchain
./wangc check examples/v08_demo.wg    # resolve imports & type-check
./wangc run examples/v08_demo.wg      # run struct, array, for-in, str helpers
./wangc run examples/typed_demo.wg    # run typed functions, f64, bool, str
./wangc run examples/ansi_cli.wg      # run with native \x1b ANSI colors
./wangc emit-c examples/v08_demo.wg   # inspect generated C99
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
| `W0302` | Undefined variable / function / struct / field / missing `main` |
| `W0303` | Duplicate declaration or wrong argument count |
| `W0304` | Reassignment / `push()` to immutable `let`, or `break`/`continue` outside loop |

## License

MIT — see [LICENSE](LICENSE).
