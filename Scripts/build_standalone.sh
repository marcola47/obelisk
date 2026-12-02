#!/usr/bin/env bash
# Builds the real-time Obelisk Standalone application (macOS / Linux).
# Linux needs the usual JUCE dev packages: libasound2-dev libfreetype-dev libx11-dev libxrandr-dev libxinerama-dev libxcursor-dev libgl1-mesa-dev
set -euo pipefail
cd "$(dirname "$0")/.."
cmake -B build-standalone -DCMAKE_BUILD_TYPE=Release -DOBELISK_STANDALONE_ONLY=ON "$@"
cmake --build build-standalone --config Release --target Obelisk_Standalone
echo
echo "Done. Look for Obelisk (or Obelisk.app) under build-standalone/Obelisk_artefacts/Release/Standalone/"
