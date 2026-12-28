# The Noto fonts and the tool that tools/gen_noto_fonts.py cuts them with.
FROM debian:trixie-slim
RUN apt-get update \
 && apt-get install -y --no-install-recommends python3-fonttools fonts-noto-cjk fonts-noto-cjk-extra fonts-noto-core fonts-noto-extra \
 && rm -rf /var/lib/apt/lists/*
