# Wang (`.wg`) Support Matrix (`v0.1.70`)

Evidence-backed matrix per backend target and capability. Every **pass** cell links to an executable check (local suite or GitHub Actions CI run). **unported** means the backend fails closed with a named error (`fail_msg`), never silent miscompilation.

> Compiler architecture: **100% pure-Wang self-hosted** (single source of truth; legacy C frontend archived at git tag `legacy-c-final`).
> - `wangc` (`bootstrap/wangc_mini.wg` → `bootstrap/seed.c`): verified bit-identical (`seed.c == s2.c == s3.c`).
> - `wang_ir` (`tools/wang_ir.wg`): zero-`cc` Linear IR compiler (`77/77` IR parity; native fixed-point `786,432 B / 0 diffs`).

## Target Summary

| Target | Output Format | `examples/*.wg` (35 runnable) | CI / Verification Evidence |
| :--- | :--- | :---: | :--- |
| **`macos-arm64`** | Raw Mach-O (zero-`cc`) | **`35/35`** | Local Apple Silicon (`77/77` IR parity, `26/26` stdlib, `786,432 B / 0 diffs` self-host, NEON 4× `2d` + `USRA.2D`) |
| **`c`** | ISO C99 (`cc -O2`) | **`35/35`** | All 35 runnable examples compile & link with `cc -O2` (`77/77` IR parity) |
| **`linux-x86_64`** | Raw ELF64 (zero-`cc`) | **`35/35`** | GitHub Actions `ubuntu-latest` (`v0.1.62` run `52703984479`: **`39/39 PASS`**) |
| **`windows-x86_64`** | Raw PE32+ `.exe` (zero-`cc`) | **`35/35`** | GitHub Actions `windows-latest` (`v0.1.62` run `52703984479`: **`40/40 PASS`**) |
| **`windows-arm64`** | Raw PE32+ `0xAA64` (zero-`cc`) | **`35/35`** | GitHub Actions `windows-11-arm` (`10.0.26200.0`) (`v0.1.62` runs `52703984479`, `52703973245`: **`21/21 PASS`**) |
| **`wasm`** | Raw `.wasm` (3/6/12 host imports) | **`21/35`** | 100% of non-`proc_run` examples; live Node.js execution (`tests/ir_test.sh`, `77/77`) |
| **`wasi`** | Raw `.wasm` (`wasi_snapshot_preview1`) | **`21/35`** | 100% of non-`proc_run` examples; 15 WASI imports incl. `args_sizes_get`/`args_get`; live `node:wasi` execution (`wcount.wasm` `6,425 B`, `tests/ir_test.sh`, `78/78`) |
| **`linux-arm64`** | Raw ELF64 (zero-`cc`) | **`35/35`** | Real `ubuntu-24.04-arm` CI job added in `v0.1.69` (`verify-x86_64.yml`); `tests/ir_test.sh` checks |
| **`--jit`** | In-memory `MAP_JIT` | — | Apple Silicon macOS (`tests/ir_test.sh`) |

## Capability Matrix (`tools/wang_ir.wg`)

| Capability | `macos-arm64` | `c` (`cc -O2`) | `linux-x86_64` | `windows-x86_64` | `windows-arm64` | `wasm` / `wasi` |
| :--- | :---: | :---: | :---: | :---: | :---: | :---: |
| `i64`, control flow, bitwise, `FN_ADDR`/`CALL_IND` | pass | pass | pass | pass | pass | pass |
| IEEE-754 `f64` scalar FP | pass | pass (`memcpy`) | pass (SSE2) | pass (SSE2) | pass (AAPCS64) | pass (`reinterpret`) |
| `struct`, `enum`, `match` guards, generic `impl` | pass | pass | pass | pass | pass | pass |
| `vec_*` (`new/clone/len/get/set/push/pop`) | pass | pass | pass | pass | pass | pass |
| `i64_to_str` (`INT64_MIN`-safe) & `strslice` | pass | pass | pass | pass | pass | pass |
| CLI args (`args_count`, `arg`) | pass | pass | pass (`_start`) | pass (`GetCommandLineA`) | pass (`GetCommandLineA`) | `wasm`: stub / `wasi`: pass |
| `strbyte`, `str_starts`, `str_ends`, `str_trim`, `str_upper`, `str_lower`, `str_join`, `str_split`, `str_index_of` | pass (native) | pass | pass (native+shim) | pass (native+shim) | pass (native+shim) | pass (native+shim) |
| `map_*` (`new/len/has/get/set/inc/del/keys`) & `sort_{str,i64}` | pass | pass | pass (shim) | pass (shim) | pass (shim) | pass |
| `fs_exists`, `fs_write`, `fs_remove`, `fs_count_lines` | pass (SWAR) | pass | pass (syscalls) | pass (Win32) | pass (Win32) | pass (host / WASI) |
| `fs_read`, `fs_size`, `fs_append`, `fs_cat`, `time_ms` | pass | pass | pass (syscalls) | pass (Win32) | pass (Win32) | pass (host / WASI) |
| `read_all_stdin`, `env_get` | pass | pass | pass (syscalls/`envp`) | pass (Win32) | pass (Win32) | pass (host / WASI) |
| `proc_run`, `proc_last_code` | pass | pass | pass (syscalls) | pass (Win32) | pass (Win32) | unported (sandboxed) |

## Notes on Semantics & Wave 8 Milestones
- **`str_len(s)`** returns the **byte length** (ASCII/UTF-8 bytes), consistent across `wangc`, `wang_ir`, and C99.
- **Native `windows-arm64` PE32+ requirements:** `ImageBase = 0x140000000`, `DllCharacteristics = 0x8140` (`DYNAMIC_BASE | NX_COMPAT | TERMINAL_SERVER_AWARE`), OS/Subsystem `6.2`, `.reloc` section (empty 12B block), `x18` preserved. Verified on real Windows 11 ARM64 (`10.0.26200.0`).
- **Wave 8 milestones (`v0.1.64 → v0.1.67`):**
  - **ARM64 NEON 4× `2d` (`8 i64/iter`) + `USRA.2D` fusion (`v0.1.64`):** Interleaved A/B benchmark (`acc ^= i + (i / 8)`, exact output `98368`): 50M **`21.74 ms`** vs scalar `82.11 ms` (**`3.78×`**) vs `clang -O2` `21.33 ms`; 200M **`70.64 ms`** vs scalar `304.19 ms` (**`4.31×`**) vs `clang -O2` **`70.86 ms`**.
  - **WASM 12-import FS/stdin host imports (`v0.1.65`):** `--target=wasm` lifted from `9/35` → **`21/35`** (all non-`proc_run` examples), keeping pure 3-import (`fib.wg`) and 6-import (`fs_append`/`time_ms`/`env_get`) modules unchanged.
  - **Real WASI Preview 1 (`v0.1.66`):** `--target=wasi` emits standard 13-import `wasi_snapshot_preview1` + `_start` + preopen prefix stripping (`21/35`), verified live in Node.js `node:wasi` with zero custom JS host shims (`fib.wg` `5,736 B`, full FS/append/cat/count_lines/env/time/stdin `6,474 B`).

## Reproduce
```sh
make bootstrap && make verify-selfhost && make test-stdlib
rm -f /tmp/wang_ir_test && bash tests/ir_test.sh
make verify-native-selfhost
```
