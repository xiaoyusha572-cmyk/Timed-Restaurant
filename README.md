# Card Adventure：C 岗位 V0 交付

2026 年《程序设计范式》联机卡组构筑冒险项目。此处仅包含 C 的 V0 原型，不是完整游戏；未预设其他成员的实现。

## 当前内容

- `network-v0/`：TCP 房主与客户端，Windows／macOS 平台适配、本机集成测试和两机操作说明。
- `enemy-v0/`：固定攻击敌人、可读取的攻击意图、独立演示及规则测试。
- `scripts/`：统一编译入口。
- `docs/`：V0 完成记录、接口交接、Git 协作和 AI 使用说明。

## macOS／Linux 构建

需要 C++17 编译器。进入本 README 所在目录后执行：

```sh
sh scripts/build-v0.sh
./enemy-v0/build/enemy_demo
./enemy-v0/build/enemy_test
```

网络实验需两个终端：

```sh
# 终端一
./network-v0/build/host
```

```sh
# 终端二；跨设备时将 127.0.0.1 换为房主实际局域网 IP
./network-v0/build/client 127.0.0.1 45678
```

自动网络测试：`python3 network-v0/tests/loopback_test.py`。需允许本机监听端口；脚本会自动关闭它自己启动的测试进程。

## Windows 构建

已验证队友使用 VS 2026 x64 工具链成功构建此前的网络原型。本次新增的敌人模块仍需 Windows 复验。

打开 **x64 Native Tools Command Prompt for VS**（需要“使用 C++ 的桌面开发”组件），进入本目录，执行：

```bat
scripts\build-v0-windows.bat
enemy-v0\build\enemy_demo.exe
enemy-v0\build\enemy_test.exe
network-v0\build\client.exe
```

若使用 MinGW-w64，确保 `g++` 可用，同一脚本会自动选择它。Windows 上输入 `cl` 能显示版本，表示 MSVC 环境就绪；普通 CMD 不一定加载其环境。

## CMake 可选入口

以上脚本不依赖 CMake。已安装 CMake 3.16 或以上时，也可使用：

```sh
cmake -S . -B build
cmake --build build --config Debug
ctest --test-dir build -C Debug --output-on-failure
```

CMake 与脚本生成目录不同，不要混用运行路径。网络程序位于 CMake 的 `build/network-v0/`，敌人演示位于 `build/`；Visual Studio 多配置生成器还会增加 `Debug/` 子目录。

## 验收及交接

- 两机步骤：`network-v0/README.md`。
- 完成情况及待补证据：`docs/C-V0验收记录.md`。
- A、B、C 的接口边界：`docs/V0接口交接.md`。
- 放入远程仓库的方法：`docs/Git协作与AI记录.md`。

自动检查见 `.github/workflows/c-v0.yml`：分别在 Windows、macOS、Linux 构建，执行敌人规则与真实回环网络测试。自动检查不能替代两台真实设备的局域网验收。

A、B 仍须各自完成最小规则和 Cocos 界面，之后才算团队整体 V0 通过。
