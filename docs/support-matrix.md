# Wang (`.wg`) Support Matrix (`v0.1.82`)

Evidence-backed matrix per backend target and capability. Every **pass** cell links to an executable check (local suite or GitHub Actions CI run). **unported** means the backend fails closed with a named error (`fail_msg`), never silent miscompilation.

> Compiler architecture: **100% pure-Wang self-hosted** (single source of truth; legacy C frontend archived at git tag `legacy-c-final`).
> - `wangc` (`bootstrap/wangc_mini.wg` → `bootstrap/seed.c`): verified bit-identical (`seed.c == s2.c == s3.c`).
> - `wang_ir` (`tools/wang_ir.wg`): zero-`cc` Linear IR compiler (`82/82` IR parity; native fixed-point **`835,584 B / 0 diffs`**).
> - Pure-Wang stdlib (`std/`): `std/json.wg` (RFC 8259), `std/regex.wg` (Thompson NFA, ReDoS-immune), `std/http.wg` (HTTP/1.1 client with chunked decoding).
> - Tooling (`tools/`): `wang_pkg.wg` (`wangc pkg`, SHA-256 `wang.lock`), `wang_lsp.wg` (`wangc lsp`, stdio JSON-RPC 2.0).

## Target Summary (`37` runnable `examples/*.wg`, excluding `math_mod.wg`)

| Target | Output Format | Examples | CI / Verification Evidence |
| :--- | :--- | :---: | :--- |
| **`macos-arm64`** | Raw Mach-O (zero-`cc`) | **`37/37`** | Local Apple Silicon (`82/82` IR parity, `26/26` stdlib, `835,584 B / 0 diffs` self-host, NEON `4×2d` + `USRA.2D`, `wapi_client.wg` `35 KB` live loopback) |
| **`c`** | ISO C99 (`cc -O2`) | **`37/37`** | All 37 compile & link cleanly (`82/82` IR parity; POSIX TCP + `getaddrinfo` DNS) |
| **`linux-x86_64`** | Raw ELF64 (zero-`cc`) | **`37/37`** | GitHub Actions `ubuntu-latest` (`v0.1.81` run [`52820752117`](https://github.com/karawangdev/wang/actions/runs/52820752117): **`44/44 PASS`**, `arena_scope`; `v0.1.78` run [`52818207488`](https://github.com/karawangdev/wang/actions/runs/52818207488): SSE2 **`14.36 ms` vs `109.14 ms` (`7.60×`)**, live `net_tcp_http`) |
| **`linux-arm64`** | Raw ELF64 (zero-`cc`) | **`37/37`** | GitHub Actions `ubuntu-24.04-arm` (`v0.1.81` run [`52820752117`](https://github.com/karawangdev/wang/actions/runs/52820752117): **`9/9 runtime + 35/35 compile PASS`**, `arena_scope`; `v0.1.78` run [`52818207488`](https://github.com/karawangdev/wang/actions/runs/52818207488): NEON+`USRA.2D` **`15.80 ms` vs `81.38 ms` (`5.15×`)**, live `net_tcp_http`) |
| **`windows-x86_64`** | Raw PE32+ `.exe` (zero-`cc`) | **`36/37`** | GitHub Actions `windows-latest` (`v0.1.81` run [`52820752117`](https://github.com/karawangdev/wang/actions/runs/52820752117): **`40/40 PASS`**; `wapi_client.wg` fails closed until optional `ws2_32.dll` port) |
| **`windows-arm64`** | Raw PE32+ `0xAA64` (zero-`cc`) | **`36/37`** | GitHub Actions `windows-11-arm` (`v0.1.81` run [`52820752117`](https://github.com/karawangdev/wang/actions/runs/52820752117): **`21/21 PASS`**; `wapi_client.wg` fails closed until optional `ws2_32.dll` port) |
| **`wasm`** | Raw `.wasm` (3/6/12 host imports) | **`22/37`** | 100% of non-`proc_run`/non-TCP examples incl. `wjson_lint.wg` (`tests/ir_test.sh`, `82/82`) |
| **`wasi`** | Raw `.wasm` (`wasi_snapshot_preview1`) | **`22/37`** | 15 WASI imports incl. `args_sizes_get`/`args_get`; live `node:wasi` (`wjson_lint.wg` **`33 KB`**, `tests/ir_test.sh`, `82/82`) |
| **`--jit`** | In-memory `MAP_JIT` | — | Apple Silicon macOS (`tests/ir_test.sh`) |

## Capability Matrix

| Capability | `macos-arm64` | `c` (`cc -O2`) | `linux-x86_64` | `linux-arm64` | `windows-x86_64` | `windows-arm64` | `wasm` / `wasi` |
| :--- | :---: | :---: | :---: | :---: | :---: | :---: | :---: |
| `i64`, control flow, bitwise, `FN_ADDR`/`CALL_IND` | pass | pass | pass | pass | pass | pass | pass |
| IEEE-754 `f64` scalar FP | pass | pass | pass (SSE2) | pass | pass (SSE2) | pass | pass |
| SIMD shift-reduce loops (50M XOR) | NEON+`USRA.2D` | `cc -O2` | SSE2 (`7.60×`) | NEON+`USRA.2D` (`5.15×`) | SSE2 (`sse2_sr.exe`) | pass | — |
| `struct`, `enum`, `match` guards, generic `impl` | pass | pass | pass | pass | pass | pass | pass |
| `vec_*` (`new/clone/len/get/set/push/pop`) | pass | pass | pass | pass | pass | pass | pass |
| `map_*` (`new/len/has/get/set/inc/del/keys`) | pass | pass | pass (shim) | pass | pass (shim) | pass (shim) | pass (tombstone `del`) |
| `std/json.wg` (RFC 8259 parse/DOM/builder/stringify) | pass | pass | pass | pass | pass | pass | pass |
| `std/regex.wg` (Thompson NFA, ReDoS-immune) | pass | pass | pass | pass | pass | pass | pass |
| `fs_*`, `read_all_stdin`, `env_get`, `time_ms` | pass | pass | pass | pass | pass | pass | pass (host / WASI) |
| `args_count`, `arg` | pass | pass | pass (`_start`) | pass (`_start`) | pass (Win32) | pass (Win32) | `wasm`: stub / `wasi`: pass |
| `proc_run`, `proc_last_code` | pass | pass | pass (syscalls) | pass (syscalls) | pass (Win32) | pass (Win32) | unported (sandboxed) |
| `net_tcp_*` & `std/http.wg` (HTTP/1.1, chunked) | pass (syscalls) | pass (`getaddrinfo`) | pass (syscalls) | pass (syscalls) | unported | unported | unported (sandboxed) |
| `arena_mark`, `arena_reset`, `arena_used` (100K flat) | pass | pass (shim) | pass | pass | unported | unported | unported |

## Notes on Semantics
- **`str_len(s)`** returns the **byte length** (ASCII/UTF-8 bytes), consistent across `wangc`, `wang_ir`, and C99.
- **Direct IPv4 vs DNS:** Raw zero-libc syscalls (`macos-arm64`, `linux-arm64`, `linux-x86_64`) parse IPv4 dotted-quad (`127.0.0.1`, etc.) with zero libc dependency; `--target=c` and `wangc` additionally support DNS hostnames via `getaddrinfo`.
- **Plain HTTP/1.1 vs HTTPS/TLS:** `std/http.wg` handles plain HTTP/1.1 (GET/POST, headers, chunked decoding). HTTPS/TLS is out of scope pre-1.0.

## Reproduce
```sh
make bootstrap && make verify-selfhost && make test-stdlib
sh tests/ir_test.sh ~/.local/bin/wang_ir
make verify-native-selfhost
```
