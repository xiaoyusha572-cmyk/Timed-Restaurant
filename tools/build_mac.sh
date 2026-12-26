#!/usr/bin/env bash
# Run from the game checkout. The script can also live in a separate tools tree.
set -euo pipefail
sdk=$(cd "${1:?Expected prepared Cocos2d-x 4.0 path}" && pwd)
build=${2:?Expected out-of-tree build path}
cmake_bin=${CMAKE_BIN:-cmake}
here=$(cd "$(dirname "$0")" && pwd)
template="$sdk/templates/cpp-template-default"
test -f Classes/Player/InputProbe.cpp
test -f "$template/proj.ios_mac/mac/main.cpp"
mkdir -p proj.ios_mac/mac Resources
for file in main.cpp Icon.icns Info.plist Prefix.pch; do
  target="proj.ios_mac/mac/$file"
  if [[ ! -e "$target" ]]; then
    cp "$template/proj.ios_mac/mac/$file" "$target"
    if [[ "$file" == Info.plist ]]; then
      sed -i '' 's/org.cocos2dx.hellocpp/org.timedrestaurant.kitchengame/' "$target"
    fi
  fi
done
rsync -r --ignore-existing "$template/Resources/" Resources/
"$cmake_bin" -S . -B "$build" -G 'Unix Makefiles' \
  -DCOCOS2DX_ROOT_PATH="$sdk" -DCMAKE_OSX_ARCHITECTURES=x86_64 \
  -DCMAKE_BUILD_TYPE=Debug -DBUILD_LUA_LIBS=OFF \
  -DCMAKE_DISABLE_PRECOMPILE_HEADERS=ON -DCMAKE_EXPORT_COMPILE_COMMANDS=ON \
  -DCMAKE_POLICY_VERSION_MINIMUM=3.5 \
  -DCMAKE_PROJECT_KitchenGame_INCLUDE="$here/mac-game.cmake" \
  -DMACOSX_BUNDLE_GUI_IDENTIFIER=org.timedrestaurant.kitchengame \
  -DMACOSX_BUNDLE_BUNDLE_NAME=KitchenGame -DMACOSX_BUNDLE_SHORT_VERSION_STRING=0.1 \
  -DMACOSX_BUNDLE_BUNDLE_VERSION=1
"$cmake_bin" --build "$build" --target KitchenGame --parallel "${JOBS:-6}"
find "$build/bin" -name KitchenGame.app -type d -print
