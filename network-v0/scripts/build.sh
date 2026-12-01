#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
mkdir -p build
"${CXX:-c++}" -std=c++17 -Wall -Wextra -Wpedantic src/host.cpp -o build/host
"${CXX:-c++}" -std=c++17 -Wall -Wextra -Wpedantic src/client.cpp -o build/client
echo 'Built: build/host and build/client'
