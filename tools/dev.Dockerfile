# The host build used for tests and the simulator, so a Windows or macOS
# workstation builds exactly what CI and a Raspberry Pi do.
FROM debian:trixie-slim
RUN apt-get update \
 && apt-get install -y --no-install-recommends build-essential cmake ninja-build git ca-certificates python3 \
 && rm -rf /var/lib/apt/lists/*
WORKDIR /src
