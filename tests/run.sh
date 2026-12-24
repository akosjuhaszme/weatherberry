#!/usr/bin/env bash
# Host tests for the code that does not need the BB10 SDK (needs g++ and zlib).
set -euo pipefail
cd "$(dirname "$0")/.."
bin=$(mktemp)
trap 'rm -f "$bin"' EXIT
"${CXX:-g++}" -std=c++11 -Wall -Wextra -Werror -fno-exceptions -fsanitize=address,undefined \
  -o "$bin" tests/test_alertparser.cpp app/src/AlertParser.cpp -lz
"$bin" tests/data
