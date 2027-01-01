# Wang Production Deploy Kit

Reference configs for running Wang micro-APIs (`examples/api_starter.wg` or `apps/notes_api.wg`) behind TLS termination (**Caddy**, **Nginx**, or **Cloudflare Tunnel**):

- [`../examples/api_starter.wg`](../examples/api_starter.wg) — reference API with per-request `arena_mark()`/`arena_reset()`, graceful `SIGTERM`, `X-Request-Id`, JSON access logs, `/health`, `/ready`, `/metrics` (Prometheus text).
- [`Dockerfile`](./Dockerfile) — multi-stage stripped binary container (non-root user `10001`).
- [`Caddyfile`](./Caddyfile) — automatic TLS 1.3, HTTP/2, HSTS, security headers, health checks.
- [`wang-api.service`](./wang-api.service) — hardened `systemd` unit.

See [`../docs/production.md`](../docs/production.md) for backup & operational guidelines.
