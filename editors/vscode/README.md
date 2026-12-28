# Wang Language (`.wg`)

Syntax highlighting and language configuration for the **Wang** (`.wg`) programming language by [KarawangDev](https://github.com/karawangdev/wang).

## Features
- Keywords (`fn`, `struct`, `enum`, `impl`, `let`, `var`, `if`, `else`, `while`, `for`, `in`, `match`, `return`, `defer`, `break`, `continue`, `import`)
- Primitive types (`i64`, `f64`, `int`, `float`, `bool`, `str`, `void`)
- Standard library builtins (`fs_*`, `str_*`, `map_*`, `json_*`, `time_*`, `pty_*`, `proc_*`, `wgrep_*`, `strip_ansi`, `sort_*`)
- Strings with escapes, line/block comments, auto-closing pairs

## Publish (Open VSX)
```sh
npx ovsx publish -p "$OVSX_PAT"
```

## License
AGPL-3.0
