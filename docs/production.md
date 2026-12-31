# Deploying Wang Services to Production

Wang micro API services (like [`apps/notes_api.wg`](../apps/notes_api.wg)) bind to loopback (`127.0.0.1:<port>`), run single-threaded over `kqueue`/`epoll`, reset request memory via `arena_mark()`/`arena_reset()`, and shut down cleanly on `SIGINT`/`SIGTERM`.

> **TLS boundary:** Do **not** expose a Wang HTTP listener directly to the public internet. Put **Caddy**, **Nginx**, or **Cloudflare Tunnel** in front of `127.0.0.1:8080` to terminate TLS 1.3, HTTP/2, and HSTS.

## 1. Build a Hardened Binary

```sh
wangc build --strip apps/notes_api.wg -o /usr/local/bin/notes_api
```

On macOS Apple Silicon, ad-hoc sign if copying outside the build directory:

```sh
codesign --force --sign - /usr/local/bin/notes_api
```

## 2. Production Checklist

- Set `NOTES_JWT_SECRET` to **>= 32 random bytes** (service fails closed without it; `--dev` is for local testing only):
  ```sh
  openssl rand -hex 32
  ```
- Bind to `127.0.0.1`, never `0.0.0.0` unless behind a firewall.
- Use **parameterized SQLite** (`sqlite_exec_params` / `sqlite_query_params_json`), never string concatenation.
- Enable WAL mode and busy timeout at startup (`PRAGMA journal_mode=WAL; PRAGMA busy_timeout=5000;`).
- Wrap every request handler with `let m = arena_mark(); ...; arena_reset(m)`.
- Call `os_install_stop_handler()` and loop on `while !os_should_stop()` for clean `SIGTERM` shutdown.
- Pass `--log` to emit single-line structured JSON logs to stdout.

## 3. Reverse Proxy (Caddy or Cloudflare Tunnel)

**Caddyfile:**
```caddy
api.example.com {
    reverse_proxy 127.0.0.1:8080
}
```

**Cloudflare Tunnel (`cloudflared`):**
```sh
cloudflared tunnel run --url http://127.0.0.1:8080 my-tunnel
```

## 4. Process Supervision (`systemd` on Linux)

```ini
[Unit]
Description=Wang Notes API
After=network.target

[Service]
ExecStart=/usr/local/bin/notes_api 8080 /var/lib/notes/notes.db 120 --log
EnvironmentFile=/etc/notes_api.env
Restart=always
RestartSec=2
KillSignal=SIGTERM
TimeoutStopSec=10
NoNewPrivileges=true
ProtectSystem=strict
ReadWritePaths=/var/lib/notes

[Install]
WantedBy=multi-user.target
```

Store `NOTES_JWT_SECRET=<64-hex-chars>` in `/etc/notes_api.env` with `chmod 600`.

## 5. SQLite Hot Backups

With WAL mode active, use SQLite's online backup command (safe while the server is running):

```sh
sqlite3 /var/lib/notes/notes.db ".backup '/var/backups/notes-$(date +%F).db'"
```
