# Wang (`.wg`) Support Matrix (`v0.1.60`)

Evidence-backed matrix per backend target and capability. Every **pass** cell links to an executable check (local suite or GitHub Actions CI run). **unported** means the backend fails closed with a named error (`fail_msg`), never silent miscompilation.

> Compiler architecture: **100% pure-Wang self-hosted** (single source of truth; legacy C frontend archived at git tag `legacy-c-final`).
> - `wangc` (`bootstrap/wangc_mini.wg` → `bootstrap/seed.c`): verified bit-identical (`seed.c == s2.c == s3.c`).
> - `wang_ir` (`tools/wang_ir.wg`): zero-`cc` Linear IR compiler (`74/74` IR parity; native fixed-point `753,664 B / 0 diffs`).

## Target Summary

| Target | Output Format | `examples/*.wg` (35 runnable) | CI / Verification Evidence |
| :--- | :--- | :---: | :--- |
| **`macos-arm64`** | Raw Mach-O (zero-`cc`) | **`35/35`** | Local Apple Silicon (`74/74` IR parity, `26/26` stdlib, `753,664 B / 0 diffs` self-host) |
| **`c`** | ISO C99 (`cc -O2`) | **`35/35`** | All 35 runnable examples compile & link with `cc -O2` (`74/74` IR parity) |
| **`linux-x86_64`** | Raw ELF64 (zero-`cc`) | **`35/35`** | GitHub Actions `ubuntu-latest` (`v0.1.56` runs `52693360924`, `52693260498`: **`39/39 PASS`**) |
| **`windows-x86_64`** | Raw PE32+ `.exe` (zero-`cc`) | **`35/35`** | GitHub Actions `windows-latest` (`v0.1.57` runs `52696921664`, `52696912059`: **`40/40 PASS`**) |
| **`windows-arm64`** | Raw PE32+ `0xAA64` (zero-`cc`) | **`17/35`** | GitHub Actions `windows-11-arm` (`10.0.26200.0`) (`v0.1.59` runs `52699983728`, `52699973671`: **`19/19 PASS`**) |
| **`wasm`** | Raw `.wasm` | **`9/35`** | Local Node.js execution (`tests/ir_test.sh`, `74/74`) |
| **`linux-arm64`** | Raw ELF64 (zero-`cc`) | — | Structural & syscall checks in `tests/ir_test.sh` (untested on Linux ARM64 CI) |
| **`--jit`** | In-memory `MAP_JIT` | — | Apple Silicon macOS (`tests/ir_test.sh`) |

## Capability Matrix (`tools/wang_ir.wg`)

| Capability | `macos-arm64` | `c` (`cc -O2`) | `linux-x86_64` | `windows-x86_64` | `windows-arm64` | `wasm` |
| :--- | :---: | :---: | :---: | :---: | :---: | :---: |
| `i64`, control flow, bitwise, `FN_ADDR`/`CALL_IND` | pass | pass | pass | pass | pass | pass |
| IEEE-754 `f64` scalar FP | pass | pass (`memcpy`) | pass (SSE2) | pass (SSE2) | pass (AAPCS64) | pass (`reinterpret`) |
| `struct`, `enum`, `match` guards, generic `impl` | pass | pass | pass | pass | pass | pass |
| `vec_*` (`new/clone/len/get/set/push/pop`) | pass | pass | pass | pass | pass | pass |
| `i64_to_str` (`INT64_MIN`-safe) & `strslice` | pass | pass | pass | pass | pass | pass |
| CLI args (`args_count`, `arg`) | pass | pass | pass (`_start`) | pass (`GetCommandLineA`) | pass (`GetCommandLineA`) | unported |
| `strbyte`, `str_starts`, `str_ends`, `str_trim`, `str_upper`, `str_lower`, `str_join`, `str_split`, `str_index_of` | pass (native) | pass | pass (native+shim) | pass (native+shim) | pass (native+shim) | partial (4/6) |
| `map_*` (`new/len/has/get/set/inc/del/keys`) & `sort_{str,i64}` | pass | pass | pass (shim) | pass (shim) | pass (shim) | pass |
| `fs_exists`, `fs_write`, `fs_remove`, `fs_count_lines` | pass (SWAR) | pass | pass (syscalls) | pass (Win32) | pass (Win32) | unported |
| `fs_read`, `fs_size`, `fs_append`, `time_ms` | pass | pass | pass (syscalls) | pass (Win32) | pass (Win32) | unported |
| `read_all_stdin`, `env_get` | pass | pass | pass (syscalls/`envp`) | pass (Win32) | unported | unported |
| `proc_run`, `proc_last_code`, `fs_cat` | pass | pass | pass (syscalls) | pass (Win32) | unported | unported |

## Notes on Semantics & Next Wave
- **`str_len(s)`** returns the **byte length** (ASCII/UTF-8 bytes), consistent across `wangc`, `wang_ir`, and C99.
- **Native `windows-arm64` PE32+ requirements:** `ImageBase = 0x140000000`, `DllCharacteristics = 0x8140` (`DYNAMIC_BASE | NX_COMPAT | TERMINAL_SERVER_AWARE`), OS/Subsystem `6.2`, `.reloc` section (empty 12B block), `x18` preserved. Verified on real Windows 11 ARM64 (`10.0.26200.0`).
- **Wave 6 milestone:** Four backends (`macos-arm64`, `c`, `linux-x86_64`, `windows-x86_64`) now compile **all 35/35 runnable `examples/*.wg`**.
- **Compilable `examples/*.wg` per target (`v0.1.60`):**
  - `macos-arm64`, `c`, `linux-x86_64`, `windows-x86_64`: **all `35/35`**
  - `windows-arm64` (`17/35`): `ansi_cli`, `fib`, `hello`, `typed_demo`, `v08_demo`, `v09_demo`, `v09_test`, `v10_demo`, `v16_test`, `v17_test`, `v20_test`, `wcount`, `wcp`, `wcsv`, `wenv`, `wlog`, `wtail`
  - `wasm` (`9/35`): `ansi_cli`, `fib`, `hello`, `typed_demo`, `v08_demo`, `v09_demo`, `v09_test`, `v20_test`, `wcsv`
  - Skipped library module: `math_mod.wg` (no `fn main()`).
- **Wave 7 candidates:**
  - `windows-arm64` (`18` remaining): `read_all_stdin` (`4×`), `env_get` (`1×`), `proc_run`/`proc_last_code`/`fs_cat` (`13×`) — straight AAPCS64 port of `v0.1.53`/`v0.1.57` toward **`35/35` across all 5 native/C backends!**

## Reproduce
```sh
make bootstrap && make verify-selfhost && make test-stdlib
rm -f /tmp/wang_ir_test && bash tests/ir_test.sh
make verify-native-selfhost
```
