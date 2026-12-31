# Wang (`.wg`) Support Matrix (`v0.1.182`)

Evidence-backed matrix per backend target and capability. Every **pass** cell links to an executable check (local suite or GitHub Actions CI run). **unported** means the backend fails closed with a named error (`fail_msg`), never silent miscompilation.

> Compiler architecture: **100% pure-Wang self-hosted** (single source of truth; legacy C frontend archived at git tag `legacy-c-final`).
> - `wangc` (`bootstrap/wangc_mini.wg` → `bootstrap/seed.c`): verified bit-identical (`seed.c == s2.c == s3.c`), polymorphic `print()`, f-string `f64`/`bool`, `proc_exec([str])`, inline C99 arrays, `pop()`, `str_is_f64`, `args_pos --`, flat-tape `jparse*`/`jpath`, `bytes_*` v4, OS CSPRNG `rand_bytes`, `fs_temp_path`, **`35/35` non-test `examples/*.wg` build PASS**, **`3/3` `apps/*.wg` build PASS**.
> - `wang_ir` (`tools/wang_ir.wg`): zero-`cc` Linear IR compiler (`85/85` IR parity; native fixed-point **`1,032,192 B / 0 diffs`** before `LC_CODE_SIGNATURE`; mixed `i64`/`f64` auto-promote, `[f64]` tracking, `opt_arena_reset_fn` loop-allocation & multi-backedge `continue` soundness fixes).
> - Pure-Wang stdlib (`std/`, **38 modules**): `base64`, `bit` (64-bit/rotl32/popcount/clz/ctz/pow2), `color` (zero-syscall ANSI styling + `NO_COLOR`/TTY helper + escape stripper), `cookie`, `csv`, `datetime`, `diff`, `dns`, `dotenv`, `heap` (zero-syscall binary min-heap), `hex` (zero-syscall string & `bytes_*` codec), `hmac`, `http`, `http_server` (incl. `16 KiB` header cap, `1 MiB` body cap, query parser, HTML/redirect/204 & MIME helpers), `http_tls`, `ini` (zero-syscall INI config parser), `json` (full UTF-8 + surrogate pairs via `chr()`), `jwt` (incl. `jwt_verify_hs256_at` `exp` check + `hmac_const_eq`), `kv`, `log`, `markdown`, `math` (zero-syscall `i64` & IEEE-754 `f64`), `path`, `queue` (zero-syscall `i64`/`str` FIFO queues), `rand` (OS CSPRNG `rand_bytes` + deterministic `rng_*`), `rate_limit`, `regex` (incl. `{n}`, `{n,}`, `{n,m}` bounded quantifiers & `regex_split`), `semver`, `set` (zero-syscall string set), `sha256`, `sort` (non-mutating `i64`/`f64`/`str` sort, binary search & dedup), `stats` (descriptive stats over `[i64]`/`[f64]`, reuses `std/math.wg`), `str` (zero-syscall trim/pad/truncate/count/reverse/lines/words/predicates), `table` (ASCII & Markdown tables, reuses `std/str.wg`), `template`, `toml`, `url`, `uuid` (incl. CSPRNG `uuid_v4()`). All **36/36** offline suites pass on `wangc` and **36/36** zero-`cc` ARM64 tests pass; **25/25** pure zero-syscall `std/` suites pass on WASM.
> - Selective opt-in bindings (`wangc` only — zero bloat when unused): SQLite3 (`sqlite_*` + parameterized `sqlite_exec_params`/`sqlite_query_params_json`, `-lsqlite3`) and verified OpenSSL TLS 1.2/1.3 (`net_tls_*`, `SSL_VERIFY_PEER` + SNI + hostname check).
> - Tooling (`tools/`): `wang_pkg.wg` v2 (`std/toml` + `std/semver` + `remove`/`update`/`tree`/`check` + SHA-256 `wang.lock`, `117 KB`), `wang_lsp.wg` v2 (12 LSP methods, live `didChange` diagnostics, `signatureHelp`, `references`, `rename`, `formatting`, `workspace/symbol`, **`278` completions**, `150 KB`), `wang_fmt.wg` (idempotent 4-space formatter + `--diff`, `51 KB`), `wang_test.wg` (auto-dispatch `wangc test`/`build` + `fs_temp_path`, `--filter`/`--skip`/`--json`, `51 KB`). Permanently gated by `tests/lsp_test.sh`, `tests/tools_test.sh`, and `tests/apps_test.sh` in CI.
> - Dogfooding apps (`apps/`): `tap_lint.wg` (homebrew-tap / krwg-tap validator & `--bump` diff preview, `82 KB`), `wang_site.wg` (static docs/blog generator w/ frontmatter, XSS-safe, `sitemap.xml`, `82 KB`), `notes_api.wg` (hardened parameterized SQLite3 + fail-closed JWT HS256 w/ `exp` + per-request `arena_mark`/`arena_reset` + `SIGTERM` + `rate_limit` + `kqueue`/`epoll`, `115 KB`; **10k soak `0.44s`, `22,473 req/s`, `0 KB` RSS delta**).

## Verified Apples-to-Apples Backend Benchmarks (Apple Silicon, `v0.1.95–v0.1.129`)

| Workload | C (`clang -O3`) | Rust `1.98.1` (`-O3`) | **Wang (`wangc`)** | **Wang (`wang_ir` zero-`cc`)** | Node.js `v26` | Python `3.15` |
| :--- | :---: | :---: | :---: | :---: | :---: | :---: |
| **200M serial XOR×mul chain** *(median-of-5)* | `251.08 ms` (`33 KB`) | `251.46 ms` (`490 KB`) | **`251.00 ms`** (`50 KB`) | **`251.00 ms`** (`16 KB`) | — | — |
| **200M throughput `i*31 ^ (i>>3)`** *(median-of-5)* | `49.84–62.30 ms` (`33 KB`) | `53.55–60.67 ms` (`490 KB`) | `50–59 ms` (`50 KB`) | **`49.00 ms`** (`16 KB`, `runs=[48–49]`) | — | — |
| **`fib(38)` recursive** *(no CTFE/auto-memo)* | **`156.21 ms`** (`33 KB`) | `158.97 ms` (`490 KB`) | `158 ms` (`50 KB`) | `178 ms` (`16 KB`, `--no-opt`) | — | — |
| **HTTP `/health` (500 req, `Connection: close`)** | `7,562 RPS` (`0.114 ms`) | — | **`6,869 RPS`** (`0.120 ms`) | **`7,018 RPS`** (`0.117 ms`, `32 KB`) | `5,768 RPS` (`0.173 ms`) | `5,730 RPS` (`0.173 ms`) |
| **HTTP 20-client keep-alive (`poll(2)` batch)** | `11,061 RPS` (`1.172 ms`) | — | **`10,815 RPS`** (`1.182 ms`, `66 KB`) | **`9,309 RPS`** (`1.256 ms`, `p95 3.59 ms`) | `16,024 RPS` (`0.836 ms`) | `12,516 RPS` (`1.206 ms`) |
| **HTTP 20-client keep-alive (`kqueue`/`epoll`)** | `10,790 RPS` (`1.190 ms`) | — | **`10,551 RPS`** (`1.160 ms`, `66 KB`) | — | `16,118 RPS` (`0.879 ms`) | — |
| **JWT HS256 (200× sign+verify)** | — | — | **`3.0 ms`** (pure Wang!) | `~30 ms` (in-proc) | `3.33 ms` (OpenSSL) | **`0.97 ms`** (OpenSSL) |
| **SQLite3 (1k tx inserts + count)** | — | — | **`1 ms`** | — | — | `2.30 ms` |

## Target Summary (`40` portable `examples/*.wg` + `2` `wangc` multi-fd servers, excluding `math_mod.wg`)

| Target | Output Format | Examples | CI / Verification Evidence |
| :--- | :--- | :---: | :--- |
| **`macos-arm64`** | Raw Mach-O (zero-`cc`) | **`40/40`** | Local Apple Silicon (`82/82` IR parity, `TCP_NODELAY` + `listen(512)`, `wapi_fullstack` `48 KB`, zero-`cc` UDP DNS `16 KB`) |
| **`c`** | ISO C99 (`cc -O2`) | **`40/40`** | Full POSIX/C99 runtime incl. `chr()`, `fs_append`, `net_poll_fd`, `net_udp_query_hex` (live UDP DNS PASS) |
| **`linux-x86_64`** | Raw ELF64 (zero-`cc`) | **`40/40`** | GitHub Actions `ubuntu-latest` (`v0.1.117–118`: **PASS**, live zero-`cc` UDP DNS `15 KB`, `TCP_NODELAY` + `listen(512)`, `wapi_fullstack` `88 KB`, SSE2 `7.60×`) |
| **`linux-arm64`** | Raw ELF64 (zero-`cc`) | **`40/40`** | GitHub Actions `ubuntu-24.04-arm` (`v0.1.117–118`: **PASS**, `ppoll`, `wapi_fullstack` `42 KB`, zero-`cc` UDP DNS `15 KB`) |
| **`windows-x86_64`** | Raw PE32+ `.exe` (zero-`cc`) | **`40/40`** | GitHub Actions `windows-latest` (`v0.1.118`: **PASS**, 11-import `ws2_32.dll`, `listen(512)`, live `WSAPoll` + live UDP DNS `19 KB`) |
| **`windows-arm64`** | Raw PE32+ `0xAA64` (zero-`cc`) | **`40/40`** | GitHub Actions `windows-11-arm` (`v0.1.118`: **PASS**, 11-import `ws2_32.dll`, `listen(512)`, live `WSAPoll` + live UDP DNS `18 KB`) |
| **`wasm`** | Raw `.wasm` (3/6/12 host imports) | **`22/40`** | Zero-syscall stdlib incl. `cookie`, `rate_limit`, `diff`, `uuid`, `semver`, `template`, `log`, `markdown`, `dns`, `jwt` |
| **`wasi`** | Raw `.wasm` (`wasi_snapshot_preview1`) | **`22/40`** | `web_sec` `9.3 KB`, `diff` `8.6 KB`, `template_log` `12 KB`, `markdown` `12 KB`, `uuid_semver` `12.2 KB`, `dns` `9.8 KB` |
| **`--jit`** | In-memory `MAP_JIT` | — | Apple Silicon macOS (`tests/ir_test.sh`) |

> Note: `examples/wapi_batch_server.wg` (`net_poll_batch`) and `examples/wapi_ev_server.wg` (`kqueue`/`epoll` `net_ev_*`) target `wangc` (`66 KB` stripped).

## Reproduce
```sh
make bootstrap && make verify-selfhost && make test-stdlib
sh tests/ir_test.sh ~/.local/bin/wang_ir
make verify-native-selfhost
```
