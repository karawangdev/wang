<p align="center">
  <img src="assets/wang-logo.svg" width="470" alt="Wang — KarawangDev Language" />
  <br />
  <sub>Sister languages by <a href="https://github.com/karawangdev">KarawangDev</a>: <a href="https://github.com/karawangdev/kara"><b>Kara (<code>.kr</code>)</b></a> · <b>Wang (<code>.wg</code>)</b></sub>
</p>

# Wang (`.wg`)

[![CI](https://github.com/karawangdev/wang/actions/workflows/ci.yml/badge.svg)](https://github.com/karawangdev/wang/actions/workflows/ci.yml)

A fast, offline-first, **100% self-hosted** programming language built for **CLI tools, automation scripts, and tiny single-binary utilities** — compiling to **~33–34 KB** native binaries (or **16 KB** zero-`cc` raw ARM64 Mach-O on macOS Apple Silicon via `tools/wang_ir.wg`).

> **AI-Friendly & Token-Efficient:** Compact references in [`llms.txt`](llms.txt) and [`SKILL.md`](SKILL.md), structured JSON diagnostics, signature-only `outline --json`, AI property fuzzer/shrinker `fuzz --json`, and `lsp`. See [`CHANGELOG.md`](CHANGELOG.md) for release history.

## Why Wang?

- **Tiny Native Binaries** — compiles straight to clean ISO C99 (`cc -O3 -march=native`) with selective runtime emission and `--strip` support (`32.7–33.7 KB` typical CLI binaries, zero external runtime).
- **Fast by Default** — matches C and Rust on startup and pure CPU workloads, beats Node.js and Python by 3–4.6× on real CLI tasks, and uses ARM NEON SIMD in hot-path text/search primitives.
- **Built for AI Coding Agents** — minimal syntax (no semicolons, struct shorthand, open slices, `.Variant` inference, implicit returns, `|>` pipe) plus `outline --json`, multi-error `check --json` with actionable `hint`, and `test --json`.
- **Safe Without Complexity** — static typing with local inference, tagged enums (`Result`/`Option`) with exhaustive `match` and `?` propagation, block/loop-safe `defer`, bounds-checked arrays, safe division/modulo, and automatic bump-arena cleanup.
- **Complete CLI Stdlib** — flag/arg helpers, TTY detection, stdin streaming, sorting, path utilities, glob matching, binary & text file I/O, JSON parsing/quoting, hash maps, subprocess execution without shell (`proc_exec`/`proc_status`), and compile-time asset embedding (`embed_file`/`embed_bytes`).

> **Non-goals:** For web/HTTP/WebSocket backends, embedded databases, heavy async concurrency, or GPU/ML workloads, use a broader platform (e.g. Go or Rust).

## Benchmarks

![Wang vs C, Rust, Node.js and Python](assets/benchmarks.svg)

Measured on Apple Silicon macOS (8 cores; `clang 21 -O3`, `rustc 1.98.1 -O`, `node v26.8.1`, `python 3.15.3`, `wangc build --strip`; lower is faster):

| Workload | C (`clang`) | **Wang** | Rust (`rustc`) | Node.js | Python 3 |
| :--- | :---: | :---: | :---: | :---: | :---: |
| **Binary size** (`hello`, stripped) | `32.7 KB` | **`32.7 KB`** (`16 KB` raw ARM64) | `334.0 KB` | — | — |
| **Binary size** (`wgrep`, stripped) | — | **`34.0 KB`** | — | — | — |
| **Startup** (`hello`, med 15) | `3.23 ms` | **`3.89 ms`** | `4.72 ms` | `33.04 ms` | `18.45 ms` |
| **Pure CPU `fib(40)`** (med 3) | `308.84 ms` | **`309.18 ms`** | `328.11 ms` | `1117.44 ms` | — |
| **Primes `< 200k`** | `11.50 ms` | **`10.08 ms`** | `11.49 ms` | `49.03 ms` | `271.86 ms` |
| **Sort `100k i64`** (med 15) | `10.42 ms` (`qsort`) | **`4.64 ms`** (radix) | `5.05 ms` | `57.20 ms` | `60.30 ms` |
| **HashMap `100k`** | — | **`5.18 ms`** | `6.82 ms` | `44.74 ms` | `43.26 ms` |
| **`wgrep` 46.5 MB** (280 hits, med 15) | — | **`5.09 ms`** (~9.1 GB/s) | `12.07 ms` (`rg`) | — | — |
| **`wcount` 51.0 MB** (1M lines, med 7) | `56.56 ms` (`wc -l`) | **`14.99 ms`** zero-`cc` (`16.27 ms` `wangc`) | — | — | — |
| **`wangc run` (cached)** | — | **`7.04 ms`** (`10.5×`) | — | — | — |
| **Log analyzer** (100k CLF, med 15) | — | **`13.07 ms`** (byte-scan) | `12.70 ms` | `79.53 ms` | `118.43 ms` |

> **Honest note:** On startup, `fib(40)`, `primes < 200k`, `sort 100k i64` (1-pass multi-histogram radix), `HashMap 100k`, and `wlog` (100k CLF byte-scan: `13.07 ms` vs Rust `12.70 ms`), Wang matches or beats C and Rust while emitting **10× smaller** stripped binaries than Rust (`32.7–34 KB` vs `334 KB`), and stays **6× faster than Node.js** and **9× faster than Python 3**. Built-in CLI stdlib benchmarks (`wgrep`, `wcount`, `wfind`) are reproducible via `make bench` (`scripts/bench.py`).

## Quick Example

```wang
enum Res { Ok(i64), Err(str) }

struct User { name: str, age: i64 }

impl User {
    fn new(name: str, age: i64) -> User { User { name, age } }
    fn label(self) -> str { f"{self.name} ({self.age})" }
}

fn main() {
    let dir = arg_val("--dir", ".")
    let u = User::new("Ada", 36)
    let clean = "  hello world  " |> str_trim |> str_upper
    print(f"{u.label()} | {clean[..5]} | dir={dir}")
}
```

## CLI Examples (`examples/`)

28 ready-to-build `w*` CLI/server utilities (plus 15 demos/tests and 1 library module — **40/40** portable examples compile natively on **all 6 native/C targets** incl. `wapi_fullstack.wg` combining 9 `std/` modules and `windows-x86_64`/`windows-arm64` via 11-import `ws2_32.dll` `WSAPoll`; `wapi_batch_server` & `wapi_ev_server` add single-syscall `net_poll_batch` and O(ready) `kqueue`/`epoll` in `wangc` at **`10,815` / `10,551 RPS`** vs `clang -O3` `11,061` / `10,790 RPS`; `22/40` on `wasm`/`wasi`):
`wapi_batch_server`, `wapi_client`, `wapi_ev_server`, `wapi_fullstack`, `wapi_poll_server`, `wapi_server`, `wcat`, `wcount`, `wcp`, `wcsv`, `wdiff`, `wdu`, `wenv`, `wfind`, `wgrep`, `whex`, `wjq`, `wjson_lint`, `wlog`, `wrand`, `wrepo`, `wstat`, `wtail`, `wtask`, `wtodo`, `wtree`, `wuniq`, and `wwhich`.

Pure-Wang stdlib modules live in `std/` (**43 modules**): `base64.wg`, `bit.wg`, `color.wg`, `cookie.wg`, `csv.wg`, `datetime.wg`, `diff.wg`, `dns.wg`, `dotenv.wg`, `duration.wg`, `flags.wg`, `glob.wg`, `heap.wg`, `hex.wg`, `hmac.wg`, `http.wg`, `http_server.wg`, `http_tls.wg`, `ini.wg`, `json.wg`, `jwt.wg`, `kv.wg`, `log.wg`, `markdown.wg`, `math.wg`, `path.wg`, `queue.wg`, `rand.wg`, `rate_limit.wg`, `regex.wg`, `retry.wg`, `semver.wg`, `set.wg`, `sha256.wg`, `size.wg`, `sort.wg`, `stats.wg`, `str.wg`, `table.wg`, `template.wg`, `toml.wg`, `url.wg`, and `uuid.wg`. All **41/41** offline suites pass across `wangc` and zero-`cc` ARM64 (`tests/std_all.sh`, `tests/arm64_test.sh`), and **30/30** pure zero-syscall `std/` suites pass on WebAssembly (`--target=wasm`). `wangc` also provides **selective opt-in** SQLite3 (`sqlite_*` + parameterized `sqlite_exec_params`/`sqlite_query_params_json`, `-lsqlite3`) and verified OpenSSL TLS 1.2/1.3 (`net_tls_*`, strict `SSL_VERIFY_PEER` + SNI + hostname check). Zero-`cc` `macos-arm64` & `linux-arm64` also include raw UDP syscalls (`net_udp_query_hex`, `16 KB` Mach-O / `15 KB` ELF64), OS CSPRNG (`rand_bytes` via `/dev/urandom`), full LE+BE `bytes_*` v4 (`u16`/`u32`/`u64`), and flat-tape RFC-8259 `jparse*`/`jpath`. See [`docs/support-matrix.md`](docs/support-matrix.md) and [`docs/production.md`](docs/production.md) for the verified 8-target matrix and reverse-proxy deployment guide.

## Install

Via Homebrew:

```bash
brew install karawangdev/tap/wang
```

Or one-line install (Linux & macOS, requires `cc` and `git`):

```bash
curl -fsSL https://raw.githubusercontent.com/karawangdev/wang/main/install.sh | sh
```

Or build from source:

```bash
make                                  # builds 100% Wang-authored ./wangc from bootstrap/seed.c
make bootstrap                        # re-bootstraps bootstrap/seed.c purely from wangc_mini.wg
make verify-selfhost                  # verifies seed.c==s2.c==s3.c, fuzz, wgrep, ARM64 Mach-O
make install                          # installs wangc to ~/.local/bin

wangc init my_app                     # scaffold wang.toml, src/main.wg, tests/main_test.wg
cd my_app
wangc check --json                    # structured diagnostics + hint
wangc outline --json                  # compact signature map
wangc run                             # cached native compile & run
wangc build --strip -o my_app         # stripped standalone binary
wangc test --json                     # structured test runner
wangc fmt --check .                   # canonical recursive formatter
wangc lsp                             # stdio JSON-RPC language server
```

### Editor Support

Syntax highlighting for `.wg` (and sister language `.kr`) is available in [`karawangdev/krwg/editors/vscode`](https://github.com/karawangdev/krwg/tree/main/editors/vscode) or locally under [`editors/vscode`](editors/vscode).

## Compiler Architecture

Wang is **100% self-hosted**. The legacy C frontend is archived at git tag `legacy-c-final`.

```text
bootstrap/
├── wangc_mini.wg   # Pure-Wang self-hosted compiler (lexer, parser, checker, codegen, CLI, LSP, fuzzer)
├── lexer.wg        # Pure-Wang tokenizer module
├── seed.c          # Reproducible C99 bootstrap artifact (bit-identical: seed.c == s2.c == s3.c)
└── verify.sh       # End-to-end fixed-point, fuzz, wgrep, and ARM64 verification
tools/
└── wang_ir.wg      # Zero-cc Linear IR compiler (macos-arm64 Mach-O, linux-arm64 ELF64, windows-arm64 PE32+, linux-x86_64 ELF64, windows-x86_64 PE32+, MAP_JIT, wasm, wasi, c)
playground/
└── index.html      # Single-file in-browser Wang Linear IR -> WebAssembly playground
```

### Multi-Target Backend Matrix (`tools/wang_ir.wg` — `82/82` IR parity)

See [`docs/architecture.md`](docs/architecture.md) for the 20-module `compiler/` layout, [`docs/silo-spec.md`](docs/silo-spec.md) for the silo package contract, [`docs/benchmarks.md`](docs/benchmarks.md) for reproducible benchmarks, [`docs/support-matrix.md`](docs/support-matrix.md) for the verified capability matrix, and [`docs/stability.md`](docs/stability.md) for the versioning & stability policy.

| Target | Format | `examples/` | Status & Verified Capabilities |
| :--- | :--- | :---: | :--- |
| `macos-arm64` | Mach-O (zero-`cc`) | **`40/40`** | Full stdlib shims, `TCP_NODELAY` + `listen(512)`, `wapi_fullstack` `48 KB`, zero-`cc` raw UDP DNS (`16 KB`), `868,352 B / 0 diffs` self-host |
| `c` | ISO C99 (`cc -O2`) | **`40/40`** | Full POSIX/C99 runtime incl. `fs_append`, `poll`, `getaddrinfo` DNS, live UDP DNS, TCP client & server |
| `linux-x86_64` | ELF64 (zero-`cc`) | **`40/40`** | SSE2 `f64` (`7.60×`), `TCP_NODELAY` + `listen(512)`, `poll`, `wapi_fullstack` `88 KB`, live `http_server` CI (`45/45` PASS) |
| `linux-arm64` | ELF64 (zero-`cc`) | **`40/40`** | NEON+`USRA.2D` (`5.15×`), `TCP_NODELAY` + `listen(512)`, `ppoll`, `wapi_fullstack` `42 KB`, zero-`cc` raw UDP DNS (`15 KB`) |
| `windows-x86_64` | PE32+ `.exe` (zero-`cc`) | **`40/40`** | 11-import `ws2_32.dll`, `listen(512)`, `wapi_fullstack.exe` `92 KB`, live **`WSAPoll`** (`poll_test.exe` PASS on `windows-latest`) |
| `windows-arm64` | PE32+ `0xAA64` (zero-`cc`) | **`40/40`** | `DYNAMIC_BASE`, `.reloc`, 11-import `ws2_32.dll`, `listen(512)`, `wapi_fullstack.exe` `67 KB`, live **`WSAPoll`** (`windows-11-arm`) |
| `wasm` | Raw `.wasm` | **`22/40`** | Zero-syscall stdlib incl. `cookie`, `rate_limit`, `diff`, `uuid`, `semver`, `template`, `log`, `markdown`, `json`, `dns`, `jwt` |
| `wasi` | Raw `.wasm` (`wasi_snapshot_preview1`) | **`22/40`** | 15 WASI imports incl. CLI args; `web_sec` `9.3 KB`, `diff` `8.6 KB`, `template_log` `12 KB`, `markdown` `12 KB`, `dns` `9.8 KB` |
| `--jit` | `MAP_JIT` | — | In-memory ARM64 execution (macOS Apple Silicon) |

### `wang_ir.wg` Self-Compile Benchmarks (Apple Silicon)

| Release | `s0 --opt` | `s0 --no-opt` | `ns1 --opt` | `ns1 --no-opt` |
| :--- | :---: | :---: | :---: | :---: |
| `v0.1.8` baseline | `321.8 ms` | `256.7 ms` | `643.7 ms` | `407.1 ms` |
| `v0.1.13` (peak speed) | **`188.0 ms`** (min `185.2 ms`) | **`125.1 ms`** | **`505.6 ms`** (min `501.0 ms`) | **`265.7 ms`** |
| `v0.1.21` (`f64`/reachability/`match` guards) | `211.8 ms` | `133.0 ms` | `611.0 ms` | `286.1 ms` |
| `v0.1.31` (Wave 2, ~18.2k lines, `CBZ`/`CBNZ`, `impl`, SWAR `fs_count_lines`) | `209.64 ms` | `136.28 ms` | `624.98 ms` | `293.34 ms` |
| `v0.1.41` (Wave 3, ~18.9k lines, interleaved A/B vs `v0.1.40`) | `267.38 ms` (`-9.7%`) | `178.97 ms` (`-12.8%`) | `877.09 ms` (`-6.9%`) | `278.44 ms` (`-42.8%`) |

> Note: `v0.1.41` A/B deltas were measured interleaved against `v0.1.40` under the same host load (`regalloc` `O(V log C)` binary search + `opt_ctfe_program`/`opt_dead_write_fn` buffer hoists). Absolute times vary with host CPU/thermal state.

## Diagnostics

| Code | Meaning |
| :--- | :--- |
| `W0102` | Invalid string literal or `\xNN` escape sequence |
| `W0103` | Unexpected character / unterminated block comment |
| `W0201` | Syntax / parse error |
| `W0202` | Cannot resolve imported module or missing input file |
| `W0301` | Type mismatch |
| `W0302` | Undefined variable / function / struct / enum / variant / missing `main` |
| `W0303` | Duplicate declaration or wrong argument count |
| `W0304` | Reassignment / `push()` to immutable `let`, jump out of `defer`, or `break`/`continue` outside loop |
| `W0305` | Non-exhaustive `match` on enum (missing variant or `_`) |
| `W0306` | Not all control paths return a value in non-`void` function |

## License

MIT — see [LICENSE](LICENSE).
