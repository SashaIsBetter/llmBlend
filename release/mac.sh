#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
export PATH="/opt/homebrew/bin:/usr/local/bin:$PATH"
if [[ -z "${QT_ROOT_DIR:-}" ]]; then
  brew install qtbase ninja cmake
  export QT_ROOT_DIR="$(brew --prefix qtbase)"
fi
export PATH="$QT_ROOT_DIR/bin:$PATH"
export MACOSX_DEPLOYMENT_TARGET=14.0
[[ "$(uname -m)" == arm64 ]] || { echo "Apple Silicon required"; exit 1; }
python3 release/deps.py
mkdir -p app data
export CMAKE_PREFIX_PATH="$QT_ROOT_DIR"
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_POLICY_VERSION_MINIMUM=3.5
cmake --build build --parallel 4
cargo build --release --locked
cp target/release/llmblend app/
for f in app/llmblend app/engine app/viewer; do codesign --force --sign - "$f"; done
if xcrun --find metal >/dev/null 2>&1 && xcrun metal --version >/dev/null 2>&1; then
  cp engine/rays.inc build/trace.metal
  xcrun metal -std=metal2.3 -DLLMB_METAL=1 -c build/trace.metal -o build/trace.air
fi
python3 release/bundle.py

