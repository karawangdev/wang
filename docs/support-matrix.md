# Wang (`.wg`) Support Matrix (`v0.1.48`)

Evidence-backed matrix per backend target and capability. Every **pass** cell links to an executable check (local suite or GitHub Actions CI run). **unported** means the backend fails closed with a named error (`fail_msg`), never silent miscompilation.

> Compiler architecture: **100% pure-Wang self-hosted** (single source of truth; legacy C frontend archived at git tag `legacy-c-final`).
> - `wangc` (`bootstrap/wangc_mini.wg` → `bootstrap/seed.c`): verified bit-identical (`seed.c == s2.c == s3.c`).
> - `wang_ir` (`tools/wang_ir.wg`): zero-`cc` Linear IR compiler (`74/74` IR parity; native fixed-point `688,128 B / 0 diffs`).

## Target Summary

| Target | Output Format | `examples/*.wg` (35 runnable) | CI / Verification Evidence |
| :--- | :--- | :---: | :--- |
| **`macos-arm64`** | Raw Mach-O (zero-`cc`) | **`35/35`** | Local Apple Silicon (`74/74` IR parity, `26/26` stdlib, `688,128 B / 0 diffs` self-host) |
| **`c`** | ISO C99 (`cc -O2`) | **`35/35`** | All 35 runnable examples compile & link with `cc -O2` (`74/74` IR parity) |
| **`linux-x86_64`** | Raw ELF64 (zero-`cc`) | **`13/35`** | GitHub Actions `ubuntu-latest` run `52686096274`: **`36/36 PASS`** |
| **`windows-x86_64`** | Raw PE32+ `.exe` (zero-`cc`) | **`9/35`** | GitHub Actions `windows-latest` run `52686096274`: **`35/35 PASS`** |
| **`wasm`** | Raw `.wasm` | **`9/35`** | Local Node.js execution (`tests/ir_test.sh`, `74/74`) |
| **`windows-arm64`** | Raw PE32+ `0xAA64` (zero-`cc`) | **`3/35`** | GitHub Actions `windows-11-arm` (`10.0.26200.0`) run `52686096274`: **`16/16 PASS`** |
| **`linux-arm64`** | Raw ELF64 (zero-`cc`) | — | Structural & syscall checks in `tests/ir_test.sh` (untested on Linux ARM64 CI) |
| **`--jit`** | In-memory `MAP_JIT` | — | Apple Silicon macOS (`tests/ir_test.sh`) |

## Capability Matrix (`tools/wang_ir.wg`)

| Capability | `macos-arm64` | `c` (`cc -O2`) | `linux-x86_64` | `windows-x86_64` | `wasm` | `windows-arm64` |
| :--- | :---: | :---: | :---: | :---: | :---: | :---: |
| `i64`, control flow, bitwise, `FN_ADDR`/`CALL_IND` | pass | pass | pass | pass | pass | pass |
| IEEE-754 `f64` scalar FP | pass | pass (`memcpy`) | pass (SSE2) | pass (SSE2) | pass (`reinterpret`) | unported |
| `struct`, `enum`, `match` guards, generic `impl` | pass | pass | pass | pass | pass | pass |
| `vec_*` (`new/clone/len/get/set/push/pop`) | pass | pass | pass | pass | pass | pass |
| `i64_to_str` (`INT64_MIN`-safe) & `strslice` | pass | pass | pass | pass | pass | pass |
| CLI args (`args_count`, `arg`) | pass | pass | pass (`_start`) | pass (`GetCommandLineA`) | unported | pass (`GetCommandLineA`) |
| `str_trim`, `str_upper`, `str_lower`, `str_join`, `str_split`, `str_index_of` | pass (native) | pass | pass (shim) | pass (shim) | partial (4/6) | unported |
| `fs_exists`, `fs_write`, `fs_remove`, `fs_count_lines` | pass (SWAR) | pass | pass (syscalls) | pass (Win32) | unported | unported |
| `fs_read`, `fs_size`, `fs_append`, `time_ms` | pass | pass | pass (syscalls) | unported | unported | unported |
| `map_*` (`new/get/set/has/del/keys`) | pass | pass | unported | unported | unported | unported |
| `proc_run`, `sort_*`, `read_all_stdin`, `env_get` | pass | pass | unported | unported | unported | unported |

## Notes on Semantics
- **`str_len(s)`** returns the **byte length** (ASCII/UTF-8 bytes), consistent across `wangc`, `wang_ir`, and C99.
- **Native `windows-arm64` PE32+ requirements:** `ImageBase = 0x140000000`, `DllCharacteristics = 0x8140` (`DYNAMIC_BASE | NX_COMPAT | TERMINAL_SERVER_AWARE`), OS/Subsystem `6.2`, and `.reloc` section (empty 12B block). Verified on real Windows 11 ARM64 (`10.0.26200.0`).
- **Compilable `examples/*.wg` per target (`v0.1.47`):**
  - `linux-x86_64` (`13/35`): `ansi_cli`, `fib`, `hello`, `typed_demo`, `v08_demo`, `v09_demo`, `v09_test`, `v10_demo`, `v16_test`, `v20_test`, `wcount`, `wcp`, `wtail`
  - `windows-x86_64` (`9/35`): `ansi_cli`, `fib`, `hello`, `typed_demo`, `v08_demo`, `v09_demo`, `v09_test`, `v20_test`, `wcount`
  - `wasm` (`9/35`): `ansi_cli`, `fib`, `hello`, `typed_demo`, `v08_demo`, `v09_demo`, `v09_test`, `v20_test`, `wcsv`
  - `windows-arm64` (`3/35`): `ansi_cli`, `fib`, `hello`
  - Skipped library module: `math_mod.wg` (no `fn main()`).

## Reproduce
```sh
make bootstrap && make verify-selfhost && make test-stdlib
rm -f /tmp/wang_ir_test && bash tests/ir_test.sh
make verify-native-selfhost
```
