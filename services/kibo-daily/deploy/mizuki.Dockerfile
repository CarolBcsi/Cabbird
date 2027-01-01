# Append to the daily Dockerfile in CI. Reuse the verified native build and
# base runtime without putting the theme toolchain or a database in the image.
FROM build AS managed-build
COPY deploy/managed.cpp deploy/panel-model.cpp ./deploy/
RUN g++ -std=c++20 -O2 -I. -Iinclude deploy/panel-model.cpp -o /kibo-panel-model
RUN g++ -I/usr/include/postgresql -std=c++20 -O2 -Wall -Wextra -Werror \
        deploy/managed.cpp -lpq -o /kibo-provision

FROM node:24.23.0-trixie-slim@sha256:83079001d4ca6bf276035aa1c7b819b9542fc87a858a4fdc52ccc014bbf92143 AS js
WORKDIR /app/mizuki
COPY mizuki/package-lock.json mizuki/package.json ./
RUN npm ci --omit=dev --ignore-scripts --no-fund --no-audit && npm cache clean --force

FROM server AS managed
USER 0
RUN apt-get update && apt-get install -y --no-install-recommends python3 \
    && rm -rf /var/lib/apt/lists/* && install -d -o 65532 -g 65532 -m 0700 /var/lib/kibo
COPY --from=managed-build /kibo-provision /kibo-panel-model /app/
COPY --from=js /usr/local/bin/node /usr/local/bin/node
COPY --from=js /app/mizuki/ /app/mizuki/
COPY web/atlas_heroes_data.hpp /app/web/
COPY mizuki/.cache/table-ssr.mjs /app/mizuki/.cache/
COPY deploy/traffic.mjs /app/deploy/
COPY mizuki/gateway.mjs mizuki/start.mjs mizuki/managed.mjs mizuki/sync-loop.mjs mizuki/catalog.mjs \
     mizuki/refresh-pools.mjs mizuki/pool-members.mjs mizuki/pools.mjs mizuki/calendar-view.mjs mizuki/guide.mjs mizuki/charts.mjs \
     mizuki/report.mjs mizuki/memory-plan.mjs mizuki/matrix.mjs mizuki/sections.mjs mizuki/render.mjs mizuki/theme-parts.mjs mizuki/theme-text.mjs mizuki/tool-charts.mjs mizuki/transport.mjs \
     mizuki/portraits.py mizuki/labels.py mizuki/rulebook.py mizuki/sync.py mizuki/weekly.py mizuki/press.py /app/mizuki/
COPY mizuki/ranking/*.mjs mizuki/ranking/*.sql /app/mizuki/ranking/
COPY mizuki/vendor/lucian/content.mjs /app/mizuki/vendor/lucian/
COPY mizuki/dist/ /app/mizuki/dist/
COPY publication/calendar.json /app/mizuki/
COPY publication/theme/ /app/theme/dist/
ARG KIBO_REVISION
LABEL org.opencontainers.image.source=https://github.com/CarolBcsi/Cabbird \
      org.opencontainers.image.description="蓝源日报 · Mizuki" \
      org.opencontainers.image.revision=$KIBO_REVISION
ENV NODE_ENV=production MIZUKI_MANAGED=1 MIZUKI_PREVIEW=1 MIZUKI_TRUST_PROXY_HOPS=1 HTTP_WORKERS=6 \
    KIBO_DB_LIMIT_MIB=880 DB_WARN_MIB=720 KIBO_MIN_FREE_MIB=512 \
    KIBO_REVISION=$KIBO_REVISION KIBO_DEMO=off
USER 65532:65532
WORKDIR /app
RUN node --input-type=module -e "await import('./mizuki/gateway.mjs');await import('./mizuki/managed.mjs');await import('./mizuki/refresh-pools.mjs')" \
    && node --input-type=module -e "import {openArchive} from './mizuki/ranking/archive-store.mjs'; \
        const disk=await openArchive('/tmp/rank-archive-check'); \
        const value=Buffer.from('archive smoke check'); const handle=await disk.put(value); \
        if(!(await disk.read(handle)).equals(value))throw Error('archive check'); \
        await disk.remove(handle); await disk.close();" \
    && rmdir /tmp/rank-archive-check \
    && test -s theme/dist/about/index.html && test -s mizuki/dist/data-table.mjs
EXPOSE 10000
STOPSIGNAL SIGTERM
ENTRYPOINT ["/usr/local/bin/node", "/app/mizuki/start.mjs"]
CMD []
