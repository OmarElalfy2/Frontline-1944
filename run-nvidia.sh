#!/usr/bin/env bash

set -euo pipefail

cd "$(dirname "$(realpath "$0")")"

BUILD_DIR="$HOME/.cache/frontline1944/rebuild"

export __NV_PRIME_RENDER_OFFLOAD=1
export __GLX_VENDOR_LIBRARY_NAME=nvidia
export __VK_LAYER_NV_optimus=NVIDIA_only

echo "========================================"
echo "       FRONTLINE 1944 - NVIDIA"
echo "========================================"

echo "Checking graphics renderer..."

glxinfo -B | grep -E \
'OpenGL vendor string|OpenGL renderer string|OpenGL core profile version'

echo "Building game..."

cmake -S . \
    -B "$BUILD_DIR" \
    -G Ninja \
    -DCMAKE_BUILD_TYPE=Release

cmake --build "$BUILD_DIR" -j "$(nproc)"

echo "Launching Frontline 1944..."

exec "$BUILD_DIR/frontline_1944" "$@"
