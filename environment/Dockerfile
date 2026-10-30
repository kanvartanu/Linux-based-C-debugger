FROM debian:bookworm

# triton-terminus-offline-runtime: tmux (Terminus-2 drives the container over tmux; the image must carry it)
RUN set -eux; \
    if command -v apt-get >/dev/null; then apt-get update && apt-get install -y --no-install-recommends tmux && rm -rf /var/lib/apt/lists/*; \
    elif command -v apk >/dev/null; then apk add --no-cache tmux; \
    elif command -v dnf >/dev/null; then dnf install -y tmux && dnf clean all; \
    elif command -v yum >/dev/null; then yum install -y tmux && yum clean all; \
    else echo "no supported package manager for tmux" >&2; exit 1; fi

WORKDIR /app

RUN apt-get update && apt-get install -y --no-install-recommends \
        gcc \
        libc6-dev \
        binutils \
        dwarfdump \
    && rm -rf /var/lib/apt/lists/*
