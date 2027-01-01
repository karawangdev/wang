# Multi-stage build for a tiny Wang micro-API behind Caddy / Cloudflare Tunnel
FROM debian:bookworm-slim AS build
RUN apt-get update && apt-get install -y --no-install-recommends gcc libc6-dev make ca-certificates && rm -rf /var/lib/apt/lists/*
WORKDIR /src
COPY . .
RUN make wangc && ./wangc build --strip examples/api_starter.wg -o /out/api_starter

FROM debian:bookworm-slim
RUN useradd -r -u 10001 -s /usr/sbin/nologin wang
COPY --from=build /out/api_starter /usr/local/bin/api_starter
USER wang
ENV API_HOST=0.0.0.0
EXPOSE 8080
ENTRYPOINT ["/usr/local/bin/api_starter", "8080"]
