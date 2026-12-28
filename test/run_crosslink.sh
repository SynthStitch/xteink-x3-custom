#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
build=$(mktemp -d)
trap 'rm -rf "$build"' EXIT
# EpdFont.cpp includes Arduino.h but its glyph and measurement routines are standalone.
touch "$build/Arduino.h"
c++ -std=c++17 -DCROSSPOINT_X3 -I"$build" -Isrc -isystem lib/EpdFont -Ilib/Utf8 \
  test/crosslink/HomeMenuTest.cpp lib/EpdFont/EpdFont.cpp lib/Utf8/Utf8.cpp -o "$build/check"
"$build/check"
