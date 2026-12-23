# Wang (`.wg`)

A clean, offline-first, general-purpose systems & CLI programming language with a real **lexer -> parser -> AST -> type checker -> C99** compiler (`wangc v0.9.0`, **104 KB** binary).

## Benchmarks (`v0.9.0`)

Measured on Apple Silicon macOS (`wangc build` compiles with `cc -O3 -march=native`; lower is faster):

![Wang v0.9.0 benchmark suite](docs/benchmark.svg)

| Workload | Tool | Time | Notes |
| :--- | :--- | :---: | :--- |
| **Search 633 files** (`Mora`, `"E0102"`) | `C99 mrgrep` | `14.83 ms` | hand-written C99 |
| | **`Wang (wgrep)`** | **`15.93 ms`** | **beats `ripgrep`**, 8-thread `pthread` + `mmap` |
| | `Rust ripgrep` | `16.21 ms` | SIMD + regex automaton |
| | `Mora mora-grep` | `34.38 ms` | single-threaded |
| | `macOS grep -rn` | `54.53 ms` | — |
| **Count 1M lines** (`50.5 MB`) | **`Wang (wcount)`** | **`15.54 ms`** | **3.1×** Python, **3.9×** `wc -l`, **8.1×** Node, **14.4×** Lua |
| **Find 633 files** (`Mora`) | **`Wang (wfind)`** | **`7.28 ms`** | **2.48× faster** than macOS `find` (`18.02 ms`) |
| **Pure CPU `fib(40)`** | **`Wang (fib.wg)`** | **`325.34 ms`** | **3.3×** Node.js (`1,076 ms`), **27.1×** Lua (`8,832 ms`) |

> **Methodology note:** `fib(40)` measures pure Wang code compiled to C99. `wgrep`, `wcount`, and `wfind` invoke Wang's selective built-in C99 CLI stdlib (`mmap`, `memchr`/`memmem`, `dirent d_type`, 8-thread `pthread`).

## Features (`v0.9.0`)

- **Real Compiler Pipeline** — Lexer, parser, AST, and static type checker (`i64`, `f64`, `bool`, `str`, `void`, `struct`, `enum`, `[T]` arrays) with diagnostics `W0102`–`W0305`.
- **Exhaustive `enum` & `match`** — `enum Status { Ok, Warn, Err }`, `Status::Ok`, `match s { ... _ => ... }`, rejecting missing variants with `W0305`.
- **Modules & Data Structures** — `import "./mod.wg"` (canonical dedup, circular-import safe), `struct` literals/mutation, and dynamic `[T]` arrays with `len()`, `push()`, indexing, and `arr[i] = v`.
- **Control Flow & Built-in Test Runner** — `let` vs `var` immutability checks, typed functions with forward calls, `if / else if / else`, `while`, `for i in a..b`, `for x in arr`, `break`, `continue`, polymorphic `print()`, `assert()`, and `wangc test <file.wg>`.
- **String & CLI Stdlib** — `str + str` concatenation, `str_split`, `str_trim`, `str_replace`, `str_starts_with`, `str_ends_with`, `str_contains`, `str_len`, `args_count`, `arg`, `env_get`, `fs_exists`, `fs_is_dir`, `fs_write`, `fs_append`, `fs_count_lines`, `fs_find_dir`, and thread-safe `wgrep_file`/`wgrep_dir`/`wgrep_auto`.
- **Single C99 Native Backend** — selective runtime emission (**33–34 KB** output binaries) with `\xNN`/`\x1b` ANSI escapes supported from day one.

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
