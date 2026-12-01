# C 岗位 V0：房主与客户端通信实验

本目录是独立的 C++17 TCP 原型，不依赖 Cocos2d-x 和第三方网络库。后续可将通信层接入游戏。本阶段验证连接、消息收发和退出后重新连接，不包含战斗状态同步。

## 文件说明

| 文件 | 用途 |
| --- | --- |
| `src/host.cpp` | 房主：监听端口，显示收到的消息，自动回复；客户端退出后继续等待 |
| `src/client.cpp` | 客户端：输入房主 IP 和端口，逐行发送消息并显示回复 |
| `src/net.hpp` | Windows／POSIX 差异、资源释放、端口解析、完整发送、消息分帧 |
| `scripts/build.sh` | macOS／Linux 编译 |
| `scripts/build-windows.bat` | Windows 编译，支持 MSVC 或 MinGW-w64 |
| `tests/loopback_test.py` | 本机真实 TCP 集成测试，需要 Python 3 |
| `发给队友.txt` | 可复制发送给队友的测试说明 |

## 1. macOS：编译和本机测试

需要 C++17 编译器。先在终端检查：

```sh
c++ --version
```

如果没有开发工具，可运行 `xcode-select --install`，按系统提示安装。打开终端，用 `cd` 进入此 README 所在的 `network-v0` 目录。路径中有空格时要加引号，也可以输入 `cd ` 后把文件夹拖入终端。

```sh
sh scripts/build.sh
```

看到 `Built: build/host and build/client` 表示成功。

**终端窗口一：启动房主，保持打开。**

```sh
./build/host
```

预期显示：

```text
HOST listening on 0.0.0.0:45678
Waiting for client...
```

**终端窗口二：同样进入 network-v0，启动客户端。**

```sh
./build/client
```

按提示输入，或直接按回车采用默认值：

```text
Host IPv4 [127.0.0.1]: 127.0.0.1
Port [45678]: 45678
```

连接成功后输入 `hello host` 并回车。客户端应显示：

```text
Reply: host received: hello host
```

房主窗口应显示：

```text
Client connected: 127.0.0.1:...
Received: hello host
Replied: host received: hello host
```

可继续输入多条消息。输入 `/quit` 并回车退出客户端，再运行客户端，应能再次连接。房主使用 Ctrl+C 停止。

也可以跳过 IP 和端口提示：

```sh
./build/client 127.0.0.1 45678
```

Linux 的编译和启动命令相同，需要已安装 C++17 编译器。

## 2. Windows：编译和启动

Windows 需要本机编译 Windows 程序，不能运行 macOS 生成的文件。

二选一：

- 已安装 Visual Studio 的 C++ 工具：打开 **x64 Native Tools Command Prompt for VS**，进入本目录。
- 已安装 MinGW-w64：确保 `g++` 在 PATH 中，打开终端进入本目录。

在命令提示符运行：

```bat
scripts\build-windows.bat
```

在 PowerShell 则运行 ` .\scripts\build-windows.bat`（忽略前导空格）。编译成功后，在两个终端分别运行：

```bat
.\build\host.exe
```

```bat
.\build\client.exe 127.0.0.1 45678
```

消息输入、回复和 `/quit` 与 macOS 相同。初次测试建议使用英文，避免终端编码干扰；程序按字节传输 UTF-8 文本，两端终端均采用 UTF-8 时可显示中文。

## 3. 两台设备进行局域网测试

1. 两台电脑连接同一局域网，分别编译自己的程序。
2. 房主查询正在使用的网络接口的 IPv4 地址：macOS 在系统设置的网络详情中查看；Windows 在 `ipconfig` 输出中查看。
3. 房主运行 `host`，默认端口为 `45678`。
4. 客户端运行 `client`，输入房主的真实局域网 IPv4 和相同端口。**跨电脑时不能填 127.0.0.1，也不能填 0.0.0.0。**
5. 客户端发送消息，双方确认收到、回复的内容一致。
6. 输入 `/quit`，再次连接，确认房主仍在等待。
7. 保存双方截图及系统、测试日期、测试结果。

系统询问网络访问时，允许程序访问用于测试的局域网。连接失败时检查：房主是否运行、IP 和端口是否正确、防火墙是否允许、校园／访客 Wi-Fi 是否隔离设备；必要时改用同一手机热点测试。

可修改端口，但两端必须一致：

```sh
./build/host 45679
./build/client 127.0.0.1 45679
```

`0.0.0.0` 表示房主监听本机所有 IPv4 接口，供本机和局域网设备连接。V0 一次处理一个客户端；另一个客户端需等当前会话结束。

## 4. 自动测试

先编译并关闭手动测试进程，再运行：

```sh
python3 tests/loopback_test.py
```

Windows 可用 `py -3 tests\loopback_test.py`。脚本自动启动房主及客户端、选择本机测试端口，并在结束时关闭房主。覆盖：多条消息、UTF-8 内容、断开后新连接、TCP 拆包／粘包、长度上限、半条消息断开、非法 IP／端口及房主未启动。

日志写入 `test-results/host.log` 和 `test-results/client.log`。Python 仅用于自动验证，运行房主和客户端不需要 Python。

## 5. 协议与代码理解

- TCP 是字节流，没有天然消息边界；本实验使用换行符 `\n` 分隔消息。
- 客户端发送一行，房主返回 `host received: 原消息`。
- 每条消息最多 4096 字节，不含分隔换行；较长合法消息返回固定确认，避免回复超过上限。
- 发送函数循环处理部分发送；接收器缓存未完成消息并处理一次收到多条消息的情况。
- 套接字由 RAII 对象释放；Windows 使用 Winsock 初始化及 `ws2_32`，macOS／Linux 使用 POSIX sockets。
- 发送和客户端等待回复设为 10 秒超时；连接建立等待时间由操作系统控制。房主等待连接／输入时保持阻塞。
- 这是单客户端、单线程实验。V1 将定义结构化战斗指令、接入权威战斗核心，并避免在 Cocos 主线程阻塞收发。
- “重新连接”指重新建立一条新会话，不是恢复上次游戏状态的“断线重连”。

## 6. 放入团队仓库

将整个 `network-v0` 目录放到团队仓库根目录，在自己的功能分支提交：

```sh
git switch -c feature/network-v0
git add network-v0
git commit -m "Add V0 TCP host and client prototype"
git push -u origin feature/network-v0
```

在 GitHub 创建 Pull Request，请队友检查。不要提交 `build/` 和 `test-results/`，本目录的 `.gitignore` 已忽略它们。此交付未自动推送到远程仓库。

按课程要求保留本次 AI 对话记录，并在项目文档注明本模块使用 AI 辅助生成；负责成员需能解释收发循环、消息边界、资源释放及异常处理。

## 7. V0 验收清单

- [ ] 本机两个进程连接并收发消息。
- [ ] 退出客户端后，房主不退出，新的客户端可以再次连接。
- [ ] 两台真实设备使用局域网 IPv4 完成相同测试。
- [ ] 队友能按说明在自己的系统上编译和启动。
- [ ] 测试结果、Git 提交和 AI 使用记录已保留。

实际已完成的验证见 `验证记录.md`；未执行的项目不要提前勾选。
