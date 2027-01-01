ARG KIBO_SERVICE_IMAGE=server

FROM debian:trixie-slim AS provision
RUN apt-get update && apt-get install -y --no-install-recommends openssl \
    && rm -rf /var/lib/apt/lists/*

FROM debian:trixie-slim AS build
RUN apt-get update && apt-get install -y --no-install-recommends \
        ca-certificates curl g++ libopencc-dev libcurl4-openssl-dev libssl-dev libpng-dev libwebp-dev libpq-dev zlib1g-dev \
    && rm -rf /var/lib/apt/lists/*
WORKDIR /src
RUN mkdir -p include/nlohmann notices \
    && curl -fsSL --retry 4 https://raw.githubusercontent.com/yhirose/cpp-httplib/v0.73.0/httplib.h -o include/httplib.h \
    && curl -fsSL --retry 4 https://raw.githubusercontent.com/yhirose/cpp-httplib/v0.73.0/LICENSE -o notices/cpp-httplib.LICENSE \
    && curl -fsSL --retry 4 https://raw.githubusercontent.com/nlohmann/json/v3.12.0/single_include/nlohmann/json.hpp -o include/nlohmann/json.hpp \
    && curl -fsSL --retry 4 https://raw.githubusercontent.com/nlohmann/json/v3.12.0/LICENSE.MIT -o notices/json.LICENSE \
    && echo 'e319edbd4013038d77ed4ed682f82f9c143a656da5cd06cd7546495da76a6363  include/httplib.h' | sha256sum -c - \
    && echo '4b45cbe16d7b71b89ae6127e26e0d90a029198ca5e958ad8e3d0b8bbed364d8b  notices/cpp-httplib.LICENSE' | sha256sum -c - \
    && echo 'aaf127c04cb31c406e5b04a63f1ae89369fccde6d8fa7cdda1ed4f32dfc5de63  include/nlohmann/json.hpp' | sha256sum -c - \
    && echo '46a65cffd1ea955132d95a8dd921640714a8d6b537d2e4e482d31145ae95b603  notices/json.LICENSE' | sha256sum -c -
COPY main.cpp *.hpp ./
COPY web/page.cpp web/*.hpp web/*.inc ./web/
COPY web/lucide.LICENSE web/solitude.LICENSE web/journal.LICENSE ./notices/
COPY web/journal-v1.woff2 web/lucide-v1.woff2 web/motion.js web/map.js ./web/
RUN mkdir -p web/art && g++ -std=c++20 -O2 -pthread -DKIBO_WITH_GUIDES=1 -DKIBO_OPENCC=1 -DKIBO_SAMPLE_IMPORT=1 -Iinclude -I/usr/include/postgresql \
    main.cpp web/page.cpp -lpq -lcurl -lopencc -lcrypto -lpng -lwebp -lz -o /kibo-daily

FROM debian:trixie-slim AS server
RUN apt-get update && apt-get install -y --no-install-recommends \
        ca-certificates curl libcurl4t64 libopencc1.1 libpng16-16t64 libwebp7 libpq5 libstdc++6 zlib1g \
    && rm -rf /var/lib/apt/lists/*
WORKDIR /app
COPY --from=build /kibo-daily /app/kibo-daily
COPY --from=build /src/notices /usr/share/doc/kibo-daily
COPY --from=build /src/web/journal-v1.woff2 /src/web/lucide-v1.woff2 /src/web/motion.js /src/web/map.js /app/web/
COPY --from=build /src/web/art /app/web/art
COPY web/catalogue-cn.jsonl web/guide-values.jsonl web/market-cn-opening.json web/shop-cn.json /app/web/
ENV BIND_ADDRESS=0.0.0.0 PORT=10000
USER 65532:65532
EXPOSE 10000
ENTRYPOINT ["/app/kibo-daily"]

# Optional single-volume Linux image. The normal service and Compose
# deployment still use the unprivileged external-database image.
FROM build AS standalone-build
COPY deploy/standalone.cpp ./deploy/
RUN g++ -std=c++20 -O2 -Wall -Wextra -Werror deploy/standalone.cpp -o /kibo-standalone

FROM postgres:17-trixie AS standalone
RUN apt-get update && apt-get install -y --no-install-recommends \
        ca-certificates openssl libcurl4t64 libopencc1.1 libpng16-16t64 libwebp7 libstdc++6 libpq5 zlib1g \
    && rm -rf /var/lib/apt/lists/*
WORKDIR /app
COPY --from=standalone-build /kibo-standalone /kibo-daily /app/
COPY --from=build /src/notices /usr/share/doc/kibo-daily
COPY --from=build /src/web/journal-v1.woff2 /src/web/lucide-v1.woff2 /src/web/motion.js /src/web/map.js /app/web/
COPY web/catalogue-cn.jsonl web/guide-values.jsonl web/market-cn-opening.json web/shop-cn.json /app/web/
COPY deploy/standalone.conf deploy/standalone.sql deploy/init.sql deploy/pg_hba.conf /app/
ENV BIND_ADDRESS=0.0.0.0 PORT=10000 HTTP_WORKERS=3 DB_WARN_MIB=246 KIBO_VOLUME_PATH=/var/lib/kibo KIBO_MIN_FREE_MIB=96 KIBO_DB_LIMIT_MIB=260
USER 0
EXPOSE 10000
STOPSIGNAL SIGTERM
ENTRYPOINT ["/app/kibo-standalone"]
CMD []

# Keep the original plugin URL and old browser-local map progress working.
# The original volume is retained. This stage cannot start a second database.
FROM node:24.23.0-trixie-slim@sha256:83079001d4ca6bf276035aa1c7b819b9542fc87a858a4fdc52ccc014bbf92143 AS compatibility
COPY deploy/legacy.mjs deploy/traffic.mjs /app/
USER 65532:65532
EXPOSE 10000
STOPSIGNAL SIGTERM
ENTRYPOINT ["/usr/local/bin/node", "/app/legacy.mjs"]
CMD []

FROM ${KIBO_SERVICE_IMAGE} AS runtime
