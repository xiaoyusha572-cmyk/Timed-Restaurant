#!/usr/bin/env bash
# 打开断言，避免优化编译时跳过测试
set -euo pipefail
cd "${1:-$(dirname "$0")/..}"
out=$(mktemp -d "${TMPDIR:-/tmp}/kitchen-a.XXXXXX")
trap 'rm -rf "$out"' EXIT
cxx=${CXX:-clang++}
standard=c++11
extra_test=
if [[ -f tests/route_test.cpp ]]; then
  standard=c++14
  extra_test=route_test
fi
flags=(-std="$standard" -Wall -Wextra -pedantic -UNDEBUG -IClasses)
if [[ ${SANITIZE:-0} == 1 ]]; then
  flags+=(-fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer)
fi
for unit in Player/station_actions FoodStation/food_station OrderFlow/order_flow; do
  "$cxx" "${flags[@]}" -c "Classes/$unit.cpp" -o "$out/${unit##*/}.o"
done
for test in player_map_contract player_motion_test chef_pose_test review_levels_test \
            editor_preview_test menu_layout_test stove_route_test station_actions_test \
            station_test order_test $extra_test; do
  "$cxx" "${flags[@]}" "tests/$test.cpp" "$out"/*.o -o "$out/$test"
  (cd "$out" && "./$test")
  echo "PASS $test"
done
