#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
: "${ZIG:=zig}"
[[ "$("$ZIG" version)" == "0.14.1" ]] || { echo "Zig 0.14.1 required" >&2; exit 1; }
mkdir -p build/native
"$ZIG" c++ -target x86_64-windows-gnu -std=c++20 -O2 -Wall -Wextra -Werror \
    -Isrc -Ithird_party/swofty -shared -static -s src/swofty/plugin.cpp -lws2_32 \
    -o build/native/input_overlay.dll

version=$(python3 -c "import json; print(json.load(open('addon/swofty.json'))['version'])")
digest=$(python3 -c "import hashlib; print(hashlib.sha256(open('build/native/input_overlay.dll', 'rb').read()).hexdigest())")
cat > build/BUILD-INFO.txt <<INFO
F1 25 Input Overlay $version experimental
DLL SHA256: $digest
Target: x86_64-windows-gnu
Compiler requirement: Zig 0.14.1, C++20, -O2
SDK: SwoftyLauncher 5d538d9a0afd6f90a417118807d86a5beb9e9c71
Input: EA UDP formats 2025 and 2026, loopback port 20777 (live pedals and F6 lap review)
No in-game validation performed.
INFO
