FROM python:3.13-slim-bookworm

# Bake verifier tooling into the verifier image. tests/test.sh should run tests,
# not install pytest or fetch packages at verify time.
RUN pip install --no-cache-dir pytest==9.1.1 pytest-json-ctrf==0.5.2

# The same toolchain environment/Dockerfile installs. The verifier compiles the
# agent's sources, and the debugger under test may shell out to objdump or
# dwarfdump the way the reference does. python:3.13-slim-bookworm is Debian 12,
# so these resolve to the gcc 12.2.0, binutils and dwarfdump the agent had.
RUN apt-get update && apt-get install -y --no-install-recommends \
        gcc \
        libc6-dev \
        binutils \
        dwarfdump \
    && rm -rf /var/lib/apt/lists/*

# Harbor does not upload tests/ in separate verifier mode; the verifier image
# must own the test files.
COPY . /tests/

# The suite is the answer key for a subject process that pytest launches. Keep
# it unreadable to the unprivileged user that subject runs as, and keep Python
# from leaving a world-readable .pyc copy of it alongside.
ENV PYTHONDONTWRITEBYTECODE=1
RUN chmod 0600 /tests/test_outputs.py

# The assertions quote exact addresses, which hold only for this compiler.
RUN gcc --version | head -1 | grep -q '12\.2\.0'

# Build the eleven debuggees from their committed sources with the command
# instruction.md pins, so the addresses the assertions quote are reproduced
# here rather than shipped as prebuilt binaries.
RUN cd /tests/test_folder && for c in *.c; do gcc -g -O0 -o "${c%.c}" "$c"; done

# Pre-create parent dirs for top-level artifacts declared in task.toml.
RUN mkdir -p /app
