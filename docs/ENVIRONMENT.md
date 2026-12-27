# macOS 构建与复核

## 复现范围

游戏基线 `97109d318128c6bdbc2ae900b0b1fe032e6964b8`。使用独立 Git 克隆和新构建目录，复用已准备的 Cocos2d-x 4.0 SDK、metal-support-22 依赖和下述兼容补丁。没有复用旧游戏包。本次未重新下载或安装 SDK。

实测环境为 macOS 26.7.3、Apple Silicon、Apple Clang 21.0.0、CMake 4.3.1、Unix Makefiles。预编译库使用 x86_64，Apple Silicon 运行需要 Rosetta。Windows 另见 [Windows CI](WINDOWS_CI.md)。

## 目录和工具

在独立的游戏克隆根目录操作。按 [README](../README.md) 核对版本。当前基线未包含新脚本，请将 A 审查目录的绝对路径赋给 AROOT。脚本随合版进入游戏目录后可直接用下方默认值。

```sh
AROOT="${AROOT:-$PWD}"
SDK="$PWD/../cocos2d-x-4.0"
BUILD="$PWD/../build-kitchen-mac"
git rev-parse HEAD
git status --short
cmake --version
clang++ --version
```

## 准备独立的 SDK

已有配好依赖和补丁的 SDK 可跳过这一步，令 SDK 指向它。新安装需要 Git、Python 3.12、CMake、命令行开发工具和 rsync。请在仓库外放置引擎，以下补丁只应用到独立的 Mac SDK。

```sh
git clone https://github.com/cocos2d/cocos2d-x.git "$SDK"
git -C "$SDK" checkout --detach e3438ed3fd10a304b7ca2cd3dad9b29fead818d2
python3 "$AROOT/.github/scripts/prepare-cocos.py" "$SDK"
git -C "$SDK" apply --check "$AROOT/tools/macos-compatibility.patch" &&
git -C "$SDK" apply "$AROOT/tools/macos-compatibility.patch"
```

依赖脚本固定 metal-support-22 的提交 14040dbbcc14c12e5783c43003d9e5890c82de26，并恢复缺失的模板资源。补丁针对 CCFontAtlas.cpp 的 iconv_t 转换和 AudioCache.h 的 functional 头文件。已打补丁时可用 `git -C "$SDK" apply --reverse --check "$AROOT/tools/macos-compatibility.patch"` 核实，无需重复应用。

## 构建和启动

```sh
bash "$AROOT/tools/build_mac.sh" "$SDK" "$BUILD"
open -n "$BUILD/bin/KitchenGame/KitchenGame.app"
```

脚本从引擎 templates/cpp-template-default 补齐 proj.ios_mac/mac 下的 main.cpp、Icon.icns、Info.plist、Prefix.pch 和缺失的 Resources 文件。已有文件保留，模板副本无需提交。可通过 CMAKE_BIN 指定 CMake 绝对路径。

默认 C++11 下，ReviewLevel 和订单对象含有默认成员初始化，联调版的花括号构造未能编译。上述命令仅在 Mac 构建时为 KitchenGame 选择 C++14，引擎仍用 C++11。切换版本请另建构建目录，避免残留资源。配乐按联调版 docs/BGM.md 从授权的本地音频导入后再配置。

## 测试与结果

```sh
bash "$AROOT/tools/check_a.sh" "$PWD"
```

脚本保持断言开启。在 A 个人版使用 C++11 跑十组，含 `tests/route_test.cpp` 的正式联调版使用 C++14 跑十一组。可设置 SANITIZE=1 另做内存和未定义行为检查。

本轮联调版 Debug 编译链接成功，应用进程启动，系统确认 KitchenGame 窗口可见。十一组逻辑测试通过。旧预编译库有链接警告。本轮没有进行完整键盘通关、音频复听或另一台 Mac 的安装验证。验收时确认选关能切换单双人，进入游戏后可见订单，复测两图移动、碰撞、动态移炉、重开和编辑器存取。
