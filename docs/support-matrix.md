# Wang (`.wg`) Support Matrix (`v0.1.94`)

Evidence-backed matrix per backend target and capability. Every **pass** cell links to an executable check (local suite or GitHub Actions CI run). **unported** means the backend fails closed with a named error (`fail_msg`), never silent miscompilation.

> Compiler architecture: **100% pure-Wang self-hosted** (single source of truth; legacy C frontend archived at git tag `legacy-c-final`).
> - `wangc` (`bootstrap/wangc_mini.wg` → `bootstrap/seed.c`): verified bit-identical (`seed.c == s2.c == s3.c`).
> - `wang_ir` (`tools/wang_ir.wg`): zero-`cc` Linear IR compiler (`82/82` IR parity; native fixed-point **`868,352 B / 0 diffs`**).
> - Pure-Wang stdlib (`std/`, **11 modules**): `json.wg` (RFC 8259), `regex.wg` (Thompson NFA, ReDoS-immune), `http.wg` (HTTP/1.1 + chunked), `http_server.wg` (HTTP/1.1 server, `:param` router, CORS/Bearer/log middleware), `base64.wg` (RFC 4648), `url.wg`, `csv.wg` (RFC 4180), `sha256.wg` (FIPS 180-4), `hmac.wg` (RFC 2104), `jwt.wg` (HS256), `kv.wg` (append-only WAL KV store).
> - Selective opt-in bindings (`wangc` only — zero overhead if unused): SQLite3 (`sqlite_*`, `-lsqlite3`) and verified OpenSSL TLS 1.2/1.3 (`net_tls_*`, `SSL_VERIFY_PEER` + SNI + hostname check).
> - Tooling (`tools/`): `wang_pkg.wg` (`wangc pkg`, zero-shell pure-Wang SHA-256 `wang.lock`), `wang_lsp.wg` (`wangc lsp`, stdio JSON-RPC 2.0).

## Target Summary (`38` runnable `examples/*.wg`, excluding `math_mod.wg`)

| Target | Output Format | Examples | CI / Verification Evidence |
| :--- | :--- | :---: | :--- |
| **`macos-arm64`** | Raw Mach-O (zero-`cc`) | **`38/38`** | Local Apple Silicon (`82/82` IR parity, `868,352 B / 0 diffs` self-host, NEON+`USRA.2D`, `wapi_server` `32 KB`, live loopback `http_server`, `auth`, `kv`) |
| **`c`** | ISO C99 (`cc -O2`) | **`38/38`** | All 38 compile & link cleanly (`82/82` IR parity; `fs_append`, POSIX TCP client/server, `getaddrinfo` DNS) |
| **`linux-x86_64`** | Raw ELF64 (zero-`cc`) | **`38/38`** | GitHub Actions `ubuntu-latest` (`v0.1.92` run [`52846160275`](https://github.com/karawangdev/wang/actions/runs/52846160275): **`45/45 PASS`**, live `http_server`, `net_tcp_http`, `arena_scope`, SSE2 `7.60×`) |
| **`linux-arm64`** | Raw ELF64 (zero-`cc`) | **`38/38`** | GitHub Actions `ubuntu-24.04-arm` (`v0.1.92` run [`52846160275`](https://github.com/karawangdev/wang/actions/runs/52846160275): **`10/10 runtime + 38/38 compile PASS`**, live `http_server`, NEON+`USRA.2D` `5.15×`) |
| **`windows-x86_64`** | Raw PE32+ `.exe` (zero-`cc`) | **`38/38`** | GitHub Actions `windows-latest` (`v0.1.92` run [`52846160275`](https://github.com/karawangdev/wang/actions/runs/52846160275): **PASS**, 10-import `ws2_32.dll` live `http_server` & `net_tcp_http`, `wapi_server.exe` `24 KB`) |
| **`windows-arm64`** | Raw PE32+ `0xAA64` (zero-`cc`) | **`38/38`** | GitHub Actions `windows-11-arm` (`v0.1.92` run [`52846160275`](https://github.com/karawangdev/wang/actions/runs/52846160275): **PASS**, 10-import `ws2_32.dll` live `http_server` & `net_tcp_http`, `wapi_server.exe` `21 KB`) |
| **`wasm`** | Raw `.wasm` (3/6/12 host imports) | **`22/38`** | 100% of non-`proc_run`/non-TCP examples incl. `json`, `regex`, `base64`, `url`, `csv`, `sha256`, `hmac`, `jwt` |
| **`wasi`** | Raw `.wasm` (`wasi_snapshot_preview1`) | **`22/38`** | 15 WASI imports incl. CLI args; live `node:wasi` (`wjson_lint` `33 KB`, `auth_test` `17.5 KB`) |
| **`--jit`** | In-memory `MAP_JIT` | — | Apple Silicon macOS (`tests/ir_test.sh`) |

## Capability Matrix

| Capability | `macos-arm64` | `c` (`cc -O2`) | `linux-x86_64` | `linux-arm64` | `windows-x86_64` | `windows-arm64` | `wasm` / `wasi` |
| :--- | :---: | :---: | :---: | :---: | :---: | :---: | :---: |
| `i64`, control flow, bitwise, `FN_ADDR`/`CALL_IND` | pass | pass | pass | pass | pass | pass | pass |
| IEEE-754 `f64` scalar FP | pass | pass | pass (SSE2) | pass | pass (SSE2) | pass | pass |
| SIMD shift-reduce loops (50M XOR) | NEON+`USRA.2D` | `cc -O2` | SSE2 (`7.60×`) | NEON+`USRA.2D` (`5.15×`) | SSE2 (`sse2_sr.exe`) | pass | — |
| `struct`, `enum`, `match` guards, generic `impl` | pass | pass | pass | pass | pass | pass | pass |
| `vec_*` & `map_*` (incl. tombstone `del`) | pass | pass | pass (shim) | pass | pass (shim) | pass (shim) | pass |
| `std/json`, `regex`, `base64`, `url`, `csv`, `sha256`, `hmac`, `jwt` | pass | pass | pass | pass | pass | pass | pass |
| `std/kv.wg` (append-only WAL + compaction) | pass | pass | pass | pass | pass | pass | — (`fs_append`) |
| `net_tcp_*` client & server + `std/http.wg` + `std/http_server.wg` | pass (syscalls) | pass (`getaddrinfo`) | pass (syscalls) | pass (syscalls) | pass (`ws2_32.dll`) | pass (`ws2_32.dll`) | unported (sandboxed) |
| `arena_mark`, `arena_reset`, `arena_used` | pass (bump) | pass (shim) | pass (bump) | pass (bump) | pass (`HeapAlloc` stub) | pass (`HeapAlloc` stub) | unported |
| `sqlite_*` (`-lsqlite3`) & `net_tls_*` (OpenSSL 3) | `wangc` only | `wangc` only | `wangc` only | `wangc` only | `wangc` only | `wangc` only | unported |

## Notes on Semantics
- **`str_len(s)`** returns the **byte length** (ASCII/UTF-8 bytes), consistent across `wangc`, `wang_ir`, and C99.
- **Direct IPv4 vs DNS:** Raw zero-libc targets parse IPv4 dotted-quad directly; `--target=c` and `wangc` also resolve DNS hostnames via `getaddrinfo`.
- **TLS / HTTPS:** `std/http.wg` handles plain HTTP/1.1; verified TLS 1.2/1.3 (`SSL_VERIFY_PEER` + SNI + hostname check) is available via selective opt-in `net_tls_*` in `wangc` (zero bloat for non-TLS binaries).

## Reproduce
```sh
make bootstrap && make verify-selfhost && make test-stdlib
sh tests/ir_test.sh ~/.local/bin/wang_ir
make verify-native-selfhost
```
