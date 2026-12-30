#!/bin/sh
# isochron Editor – writes tools/editor/app/src/model.js from the firmware sources: the menus,
# ranges, names and factory values the editor shows, taken from the same code as the module.
# Needs a C++17 compiler for the computer (g++ or clang++); lays the result out with Prettier
# when it is installed (settings in .prettierrc.json).
# Copyright (C) 2026 alh (alh@rawmedium.org) – GPLv3, see LICENSE
set -e
T=$(cd "$(dirname "$0")/../.." && pwd)
D=$(mktemp -d)
SRCS=$(ls "$T"/src/engine/*.cpp | grep -v preset_json.cpp)
${CXX:-g++} -std=gnu++17 -O1 -w -I"$T/tools/editor/host" -I"$T/src" -I"$T/third_party/ArduinoJson/src" \
  "$T/tools/editor/gen_model.cpp" $SRCS "$T/src/hal/calibration.cpp" "$T/src/hal/cv_cal.cpp" -o "$D/gen"
"$D/gen" > "$T/tools/editor/app/src/model.js"
rm -rf "$D"
if command -v prettier >/dev/null; then prettier --config "$T/.prettierrc.json" --write "$T/tools/editor/app/src/model.js" >/dev/null; fi
echo "tools/editor/app/src/model.js"
