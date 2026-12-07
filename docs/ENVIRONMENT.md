# 开发环境记录

## 统一版本

本分支的 Windows KitchenGame 已按 PR #2 的 `HANDOFF.txt` 切换到 **Cocos2d-x 4.0 / Win32**，自动构建配置见 [WINDOWS_CI.md](WINDOWS_CI.md)。B 的本地验证环境为 VS 2026、CMake 4.3.1、Python 3.12；云端验证以 Actions 实际结果为准。macOS 4.0 尚未验证。

以下为此前独立 3.17 示例的历史环境记录，不作为当前厨房工程的构建要求。

此前约定使用 Cocos2d-x **3.17 原版标签** `cocos2d-x-3.17`，不与 3.17.2 或 4.0 混用。对应官方依赖标签为 `v3-deps-142`。

- 引擎提交：`5c381d8ee60078b1ff8380b794836ea61d4ed2ee`
- 依赖提交：`5f8bf9a10f7eb19a16261b92f74624b1b6521a82`
- 引擎来源：https://github.com/cocos2d/cocos2d-x/tree/cocos2d-x-3.17
- 依赖来源：https://github.com/cocos2d/cocos2d-x-3rd-party-libs-bin/tree/v3-deps-142

VS Code 用来编辑文件；真正的编译由平台编译工具和 CMake 完成。成员不必使用相同编辑器，但需要使用一致的引擎与游戏源码。

## 已验证的本地 Mac 示例

| 项目 | 记录 |
| --- | --- |
| 验证日期 | 2026-12-03 |
| 系统 | macOS 26.7.3，Apple 芯片 |
| 编译器 | Apple Clang 21.0.0，Command Line Tools |
| 构建工具 | CMake 3.31.6，Unix Makefiles |
| 引擎与依赖 | Cocos2d-x 3.17 / v3-deps-142 |
| 目标架构 | x86_64，经 Rosetta 运行 |
| 验证结果 | 独立示例配置、编译、链接成功；截图确认 3.17 标题、图片及约 60 FPS |

这是本机独立示例的验证记录，**不是当前仓库的跨平台构建承诺**。示例、引擎、预编译库和本机启动脚本尚未随本次基础文档提交到仓库。

旧引擎在新版 SDK 下使用了局部兼容补丁：`iconv_t` 显式转换、音频头包含 `<functional>`、Bullet shuffle 掩码限制为 8 位、旧 Mac 音频兼容符号加前缀。正式接入工程时应一并纳入补丁与应用说明，不能让队友依赖未记录的本机改动。

## Windows 与其他成员

目前未记录三位成员各自在同一份厨房工程上的构建结果。Windows 成员需要对应的 C++ 编译工具、SDK 和 Windows 依赖，不能复制 Mac 的 `.command` 脚本或 Mac 静态库当作 Windows 环境。

待工程骨架合入后，由 Windows 成员实测并记录 Visual Studio/工具集、Windows SDK、CMake 版本及构建方式，再发布团队统一步骤。当前不指定未经验证的 Visual Studio 版本。

## 工程接入后必须补齐

- 引擎、第三方依赖及本地补丁如何获取和应用。
- 从干净克隆开始的依赖准备命令与 CMake 配置、编译命令。
- Windows 与 macOS 各自的启动入口、资源目录和游戏键位。
- 由第二位成员按 README 独立构建的实际结果。

在以上内容补齐前，克隆本仓库只会取得文档和基础配置，不能启动厨房游戏。
