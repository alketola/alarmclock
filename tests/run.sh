#!/bin/sh
# Host tests; no board needed.
set -e
cd "$(dirname "$0")/.."
bin=$(mktemp)
trap 'rm -f "$bin"' EXIT
g++ -std=c++17 -Wall -Wextra -g -fsanitize=address,undefined \
  tests/test_logic.cpp src/ui/ui.cpp src/clock/alarm_logic.cpp -o "$bin"
"$bin"
python3 -m unittest discover -q -s tests
