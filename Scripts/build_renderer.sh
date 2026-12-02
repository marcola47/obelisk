#!/usr/bin/env bash
# Builds obelisk_render, the command-line WAV renderer. No JUCE and no downloads needed.
set -euo pipefail
cd "$(dirname "$0")/.."
cmake -B build-renderer -DCMAKE_BUILD_TYPE=Release -DOBELISK_RENDER_ONLY=ON "$@"
cmake --build build-renderer --config Release
echo
echo "Done: build-renderer/obelisk_render  (run it with --help)"
