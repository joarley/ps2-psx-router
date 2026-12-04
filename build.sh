#!/bin/sh
# Builds inside the official ps2dev container.
# Usage: ./build.sh            (uses docker or podman, whichever exists)
set -e
IMAGE=docker.io/ps2dev/ps2dev:latest
CMD='apk add --no-cache make git curl >/dev/null 2>&1 || true; git config --global --add safe.directory /src; make -C /src'
for tool in docker podman; do
  if command -v $tool >/dev/null 2>&1; then
    exec $tool run --rm -v "$(pwd):/src" $IMAGE sh -c "$CMD"
  fi
done
echo "docker or podman not found" >&2; exit 1
