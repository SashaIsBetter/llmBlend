#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
export PATH="$PATH:/opt/homebrew/bin:/usr/local/bin"
if [[ -z "${QT_ROOT_DIR:-}" ]]; then
  brew install qtbase ninja cmake
  export QT_ROOT_DIR="$(brew --prefix qtbase)"
fi
export PATH="$QT_ROOT_DIR/bin:$PATH"
export MACOSX_DEPLOYMENT_TARGET=14.0
[[ "$(uname -m)" == arm64 ]] || { echo "Apple Silicon required"; exit 1; }
mkdir -p build
if xcrun --find metal >/dev/null 2>&1 && xcrun metal --version >/dev/null 2>&1; then
  cp engine/rays.inc build/trace.metal
  xcrun metal -std=macos-metal2.3 -DLLMB_METAL=1 -c build/trace.metal -o build/trace.air
  sed -n '/^const char \*studio=R"MSL(/,/^)MSL";/p' viewer/metal.mm | sed '1d;$d' > build/viewport.metal
  grep -q 'shadeScene' build/viewport.metal
  xcrun metal -std=macos-metal2.3 -c build/viewport.metal -o build/viewport.air
fi
python3 release/deps.py
mkdir -p app data
export CMAKE_PREFIX_PATH="$QT_ROOT_DIR"
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_POLICY_VERSION_MINIMUM=3.5
cmake --build build --parallel 4
cat > build/exception.cpp <<'CPP'
#include <stdexcept>
#include <cstdio>
int main(){
  try {throw std::runtime_error("exception check");}
  catch(const std::exception& e){std::puts(e.what());return 0;}
  catch(...){std::puts("uncategorized");return 1;}
}
CPP
c++ -O3 build/exception.cpp -o build/exception
build/exception || echo "Toolchain failed exception check"
ninja -C build -t commands engine | grep -E ' -c .*/engine/main.cpp$| -o .*/app/engine ' || true
python3 - <<'PY'
import json,subprocess
bad=json.dumps({"scene":{}})+"\n"
worker=subprocess.run(["app/engine"],input=bad*2,text=True,capture_output=True)
print(worker.stderr)
worker.check_returncode()
assert [json.loads(row)["error"] for row in worker.stdout.splitlines()]==["invalid project"]*2
PY
cargo build --release --locked
cp target/release/llmblend app/
for f in app/llmblend app/engine app/viewer; do codesign --force --sign - "$f"; done
python3 release/bundle.py

