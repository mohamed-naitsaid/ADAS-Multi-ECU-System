#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
tmp=$(mktemp -d); trap 'rm -rf "$tmp"' EXIT
for t in tests/test_can.cpp tests/test_can_diagnostics.cpp tests/test_can_safety.cpp tests/test_can_timeouts.cpp tests/test_physical.cpp; do
  g++ -std=c++17 -Wall -Wextra -Werror -pedantic "$t" -o "$tmp/test"; "$tmp/test"
done
cc -std=c11 -Wall -Wextra -Werror -Ibackend/generated tests/test_cvc_original.c backend/generated/CVC_NODE.c backend/generated/rt_nonfinite.c -lm -o "$tmp/cvc"
"$tmp/cvc"
