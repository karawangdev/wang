#!/bin/sh
# tests/lsp_test.sh — Smoke & live-effects regression gate for tools/wang_lsp.wg
set -eu

WANG_LSP="${1:-./tools/wang_lsp}"
TMPD="$(mktemp -d)"
trap 'rm -rf "$TMPD"' EXIT

if [ ! -x "$WANG_LSP" ]; then
    ./wangc build --strip tools/wang_lsp.wg -o "$TMPD/wang_lsp"
    command -v codesign >/dev/null 2>&1 && codesign --force --sign - "$TMPD/wang_lsp" >/dev/null 2>&1 || true
    WANG_LSP="$TMPD/wang_lsp"
fi

python3 - "$WANG_LSP" <<'PYEOF'
import json, subprocess, sys, tempfile, os
def frame(o):
    b = json.dumps(o).encode()
    return f"Content-Length: {len(b)}\r\n\r\n".encode() + b
code = "fn gen_tok() -> i64 { return rand_bytes(16) }\nfn calc(x: f64) -> f64 { return x }\nfn main() {\n    let x: i64 = 1\n    x = 2\n    exit(x)\n}\n"
with tempfile.NamedTemporaryFile("w", suffix=".wg", delete=False) as f:
    f.write(code); p = f.name
try:
    uri = "file://" + p
    msgs = [
        {"jsonrpc":"2.0","id":1,"method":"initialize","params":{}},
        {"jsonrpc":"2.0","method":"textDocument/didOpen","params":{"textDocument":{"uri":uri,"languageId":"wang","version":1,"text":code}}},
        {"jsonrpc":"2.0","id":2,"method":"textDocument/hover","params":{"textDocument":{"uri":uri},"position":{"line":0,"character":4}}},
        {"jsonrpc":"2.0","id":3,"method":"textDocument/hover","params":{"textDocument":{"uri":uri},"position":{"line":1,"character":4}}},
        {"jsonrpc":"2.0","id":4,"method":"textDocument/completion","params":{"textDocument":{"uri":uri},"position":{"line":2,"character":0}}},
        {"jsonrpc":"2.0","id":6,"method":"textDocument/codeAction","params":{"textDocument":{"uri":uri},"range":{"start":{"line":4,"character":4},"end":{"line":4,"character":5}},"context":{"diagnostics":[{"code":"A0504","message":"cannot assign to immutable variable 'x'"}]}}},
        {"jsonrpc":"2.0","id":7,"method":"textDocument/codeAction","params":{"textDocument":{"uri":uri},"range":{"start":{"line":5,"character":4},"end":{"line":5,"character":8}},"context":{"diagnostics":[]}}},
        {"jsonrpc":"2.0","id":8,"method":"textDocument/codeAction","params":{"textDocument":{"uri":uri},"range":{"start":{"line":3,"character":8},"end":{"line":3,"character":9}},"context":{"diagnostics":[{"code":"A0403","message":"unused variable 'x'"}]}}},
        {"jsonrpc":"2.0","id":5,"method":"shutdown"},
        {"jsonrpc":"2.0","method":"exit"},
    ]
    raw = b"".join(frame(m) for m in msgs)
    out = subprocess.check_output([sys.argv[1]], input=raw)
    resps = {}
    i = 0
    while i < len(out):
        j = out.find(b"\r\n\r\n", i)
        if j < 0: break
        hdr = out[i:j].decode()
        ln = int([l.split(":")[1].strip() for l in hdr.split("\r\n") if l.lower().startswith("content-length")][0])
        body = json.loads(out[j+4:j+4+ln].decode())
        if "id" in body: resps[body["id"]] = body.get("result")
        i = j + 4 + ln
    assert "documentSymbolProvider" in resps[1]["capabilities"]
    assert resps[1]["capabilities"].get("codeActionProvider") is True
    assert "Fs" in resps[2]["contents"]["value"], f"expected Fs in {resps[2]}"
    assert "pure" in resps[3]["contents"]["value"], f"expected pure in {resps[3]}"
    comps = resps[4]["items"] if isinstance(resps[4], dict) else resps[4]
    labels = {c["label"] for c in comps}
    for need in ("rand_bytes", "rand_token", "uuid_v4", "sqrt_f64", "bytes_u64_be", "bytes_u16_be", "jparse", "jpath", "fs_temp_path"):
        assert need in labels, f"missing completion {need}"
    assert any("var" in a["title"] for a in resps[6]), f"missing A0504 quickfix: {resps[6]}"
    assert any("os_exit" in a["title"] for a in resps[7]), f"missing os_exit quickfix: {resps[7]}"
    assert any("'_'" in a["title"] for a in resps[8]), f"missing unused prefix quickfix: {resps[8]}"
    print(f"LSP_TEST_ALL_PASS ({len(comps)} completions, 3 codeActions)")
finally:
    os.unlink(p)
PYEOF
