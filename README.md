# Wang (`.wg`)

A clean, offline-first, general-purpose systems & CLI programming language with a real **lexer -> parser -> AST -> type checker -> C99** compiler (`wangc v0.7.0`).

## Features (`v0.7.0`)

- **Real Compiler Pipeline** — Lexer, recursive-descent/precedence-climbing parser, AST, and static type checker (`i64`, `f64`, `bool`, `str`, `void`) with diagnostics `W0102`–`W0304`.
- **Single C99 Native Backend** — zero split between a limited native mode and a heavy runtime; selective runtime emission links only what your program calls.
- **Immutability & Control Flow** — `let` (immutable) vs `var` (mutable), typed functions (`fn avg2(a: f64, b: f64) -> f64`), `if / else if / else`, `while`, `break`, `continue`, forward calls, polymorphic `print()`, and string equality (`==` / `!=`).
- **Full String Escapes from Day One** — supports `\xNN` / `\x1b` ANSI terminal colors natively.
- **Safe CLI Runner** — `mkstemp`/`mkstemps` temp files and direct `fork`/`execvp` execution (no `system()` shell injection).
- **High-Performance CLI Runtime** — `args_count`, `arg`, `env_get`, `fs_exists`, `fs_is_dir`, `fs_write`, `fs_append`, `str_contains`, `str_len`, `fs_count_lines` (`mmap` + `memchr` + `madvise`), `fs_find_dir` (`dirent d_type` + 64 KB buffer), and thread-safe `wgrep_file`/`wgrep_dir`/`wgrep_auto` (8-thread `pthread`, batch dequeue, binary skip, per-thread output buffer).

## Quick Start

```bash
make                                  # builds ./wangc (v0.7.0)
make test                             # runs all 12 smoke tests

./wangc doctor                        # check local toolchain
./wangc check examples/typed_demo.wg  # lex, parse & type-check
./wangc run examples/typed_demo.wg    # run typed functions, f64, bool, str
./wangc run examples/ansi_cli.wg      # run with native \x1b ANSI colors
./wangc emit-c examples/fib.wg        # inspect generated C99
./wangc build examples/wgrep.wg -o wgrep
```

## Diagnostics

| Code | Meaning |
| :--- | :--- |
| `W0102` | Invalid string literal or `\xNN` escape sequence |
| `W0103` | Unexpected character / unterminated block comment |
| `W0201` | Syntax / parse error |
| `W0301` | Type mismatch |
| `W0302` | Undefined variable / function / missing `main` |
| `W0303` | Duplicate declaration or wrong argument count |
| `W0304` | Reassignment to immutable `let` or `break`/`continue` outside loop |

## License

MIT — see [LICENSE](LICENSE).
