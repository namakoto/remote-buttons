#!/bin/sh
# Build into build/remote-buttons. Needs g++, pkg-config and the Qt 6 Widgets development files.
# Cross-build: set CXX, QTFLAGS (compile and link flags) and INPUT_CODES (the target's header).
set -eu
cd "$(dirname "$0")"
codes=${INPUT_CODES:-/usr/include/linux/input-event-codes.h}
mkdir -p build
{ echo "static const char *const kKeys[] = {"
  sed -nE 's/^#define (KEY_([A-Z0-9_]+)|(BTN_(LEFT|RIGHT|MIDDLE|SIDE|EXTRA)))[[:space:]].*/\1/p' "$codes" |
    grep -vE '^KEY_(RESERVED|MAX|CNT|MIN_INTERESTING)$' | sed 's/^KEY_//' | tr A-Z a-z | sed 's/.*/"&",/'
  echo "};"; } > build/keys.h
flags=${QTFLAGS:-$(pkg-config --cflags --libs Qt6Widgets)}
# shellcheck disable=SC2086
${CXX:-g++} -std=c++17 -O2 -fPIC -Wall -Wextra -Ibuild -o build/remote-buttons src/remote-buttons.cpp $flags
echo "built build/remote-buttons"
