#!/bin/sh
# Builds the rapidyaml and igname addons.
#   ./build.sh                     for the `node` in PATH (node-gyp fetches its headers)
#   ./build.sh /path/to/node-src   for a Node.js source checkout with a Release build
set -e
cd "$(dirname "$0")/native"
if [ -n "$1" ]; then
  NODE_DIR="$(cd "$1" && pwd)"
  "$NODE_DIR/out/Release/node" "$NODE_DIR/deps/npm/node_modules/node-gyp/bin/node-gyp.js" \
    rebuild --nodedir="$NODE_DIR" --release
else
  npx --yes node-gyp rebuild --release
fi
