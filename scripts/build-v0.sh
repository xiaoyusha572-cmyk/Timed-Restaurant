#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
sh network-v0/scripts/build.sh
mkdir -p enemy-v0/build
"${CXX:-c++}" -std=c++17 -Wall -Wextra -Wpedantic -Ienemy-v0/include enemy-v0/src/demo.cpp -o enemy-v0/build/enemy_demo
"${CXX:-c++}" -std=c++17 -Wall -Wextra -Wpedantic -Ienemy-v0/include enemy-v0/tests/fixed_attack_test.cpp -o enemy-v0/build/enemy_test
echo 'V0 build complete: network-v0/build and enemy-v0/build'
