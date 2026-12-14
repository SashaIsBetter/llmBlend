#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
export PATH="/opt/homebrew/bin:/usr/local/bin:$PATH"
brew install qtbase vulkan-loader molten-vk ffmpeg ninja cmake
python3 release/deps.py
mkdir -p app data
export CMAKE_PREFIX_PATH="$(brew --prefix qtbase)"
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_POLICY_VERSION_MINIMUM=3.5
cmake --build build --parallel 4
cargo build --release --locked
cp target/release/llmblend app/
for f in app/llmblend app/engine app/viewer; do codesign --force --sign - "$f"; done
python3 release/bundle.py

