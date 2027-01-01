#!/usr/bin/env bash
# Only a public release checkout and public editorial data go into this build.
set -euo pipefail
cd "$(dirname "$0")/.."
base=$PWD
stage="$RUNNER_TEMP/daily-build"
export ASTRO_TELEMETRY_DISABLED=1
mkdir -p "$stage" "$base/publication"
theme="$stage/theme"
cache="$stage/resources"
pin="$(python3 -c 'import sys;sys.path.insert(0,"mizuki");import theme;print(theme.PIN)')"
[[ "$pin" =~ ^[a-f0-9]{40}$ ]]
git init -q "$stage/source"
git -C "$stage/source" fetch --no-tags --depth 1 https://github.com/LyraVoid/Mizuki.git "$pin"
git -C "$stage/source" worktree add --detach "$theme" "$pin"
cd "$theme"
pnpm install --frozen-lockfile --ignore-scripts
cd "$base/mizuki"
npm ci --ignore-scripts --no-audit --no-fund
node pack.mjs
python3 publication.py "$cache" "$RUNNER_TEMP/art-by-digest"
# Re-publish only public, independently reconciled weekly totals.
python3 sync.py public "$cache/public" --origin "$MIZUKI_ORIGIN" --edition --reuse
node refresh-pools.mjs "$cache"
python3 theme.py "$theme" "$cache" --origin "$MIZUKI_ORIGIN/"
cd "$theme"
node node_modules/astro/bin/astro.mjs build
node_modules/.bin/pagefind --site dist
cd "$base/mizuki"
node icons.mjs "$theme"
cd "$base"
python3 mizuki/check-publication.py "$theme/dist"
cp -R "$theme/dist" publication/theme
cp "$cache/calendar.json" publication/
# Keep the Railway/default context independent of the optional web layer.
{ cat Dockerfile; echo; cat deploy/mizuki.Dockerfile; } > publication/Dockerfile
{ cat .dockerignore; echo; cat deploy/mizuki.context; } > publication/Dockerfile.dockerignore
test -s publication/theme/about/index.html
test -s mizuki/dist/client.mjs
