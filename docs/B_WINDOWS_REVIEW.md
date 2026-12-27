# B 模块 Windows 构建与交付验收

以下本机验收记录基于历史联调提交 [`03666c7`](https://github.com/xiaoyusha572-cmyk/Timed-Restaurant/commit/03666c727ca33db9f5a62017629d608917a57008)。B 复核范围包括食材工位、订单交付接口、食材图集及配乐制备。下方构建命令已按正式源码 `89c10ed` 的 CMake 目标名称更新；历史验收数据不变。最终实机验收仍需以三人确认的交付包为准。

## 从源码构建

使用 Visual Studio 2026 的 C++ 桌面开发组件、Win32 工具链、CMake、Python 3 和 Cocos2d-x 4.0。引擎根目录应包含 `cmake/Modules/CocosBuildSet.cmake`。首次准备引擎依赖和模板字体、图标时，参照 [环境说明](ENVIRONMENT.md) 和 [Windows CI](WINDOWS_CI.md)。播放器使用的本地循环音轨按 [背景音乐](BGM.md) 准备。

在仓库根目录运行 PowerShell。以下引擎和 Python 路径为本机示例，按自己的安装位置修改。若 `cmake` 未加入 PATH，将其替换为 VS 自带的 `cmake.exe` 完整路径。

```powershell
$sdk = 'D:/cocos2d-x-4.0'
$pythonExe = 'D:/python/python.exe'
cmake -S . -B build-win32 -G 'Visual Studio 18 2026' -A Win32 `
    "-DCOCOS2DX_ROOT_PATH=$sdk" "-DPYTHON_COMMAND=$pythonExe" `
    '-DCMAKE_POLICY_VERSION_MINIMUM=3.5' '-DTIMED_RESTAURANT_BUILD_FOOD_TESTS=ON'
cmake --build build-win32 --config Release --target KitchenGame station_test order_test route_test -- /m:1 /nr:false
ctest --test-dir build-win32 -C Release --output-on-failure
```

将上面两处 `Release` 换成 `Debug` 可验另一套配置。在 VS 中可打开 `build-win32` 生成的解决方案，选择 Win32 和相应配置。可执行文件位于 `build-win32/bin/KitchenGame/Release/KitchenGame.exe`。从同目录启动，打包时保留 DLL、`Resources` 和许可说明。

## 验收记录

- 本机 Win32 Debug 和 Release 均构建成功，仓库 CMake 注册的 `food_station_contract`、`order_flow_contract`、`kitchen_route_test` 各通过 3/3。另用 A 分支的资源检查脚本检查两种配置，各验证 55 项资源以及可执行文件和 DLL；本次源码构建未导入本地配乐。编译仍有类型转换和默认库链接警告。
- 同一份源码另用本地独立测试工程运行仓库内的 11 组回归，Debug 与 Release 各通过 11/11，涵盖地图、角色、编辑器、工位、订单和双图出餐路线。合版后的测试入口见 [README](../README.md)。
- 联调版的 GitHub Actions 中，Win32 Debug 和 Release 已完成编译和资源检查，运行包在上传步骤失败，该次运行没有可下载制品。[运行记录](https://github.com/xiaoyusha572-cmyk/Timed-Restaurant/actions/runs/51921014829)
- B 已在此前基于 `2e35748` 的 Windows 带配乐包复听。最终合版包的听感应以同一提交重打包后的实机复测为准。

正式源码 `89c10ed` 的 [Windows CI](https://github.com/xiaoyusha572-cmyk/Timed-Restaurant/actions/runs/52055193527) 已完成 Debug、Release 构建及运行资源检查；该次未上传运行包，也未执行实机操作或全部单元测试。

## 最终实机复测

1. 在干净目录解压最终 Windows 完整包，启动后检查选关、地图编辑器和订单图标，切换两张地图与单双人模式。Windows 开启中文输入法复核选关和双人操作。
2. 两图各按订单跑五道正式菜。检查茄子和南瓜的切配前置条件、空装盘台暂放生料、烤焦后取出并扔入垃圾桶，以及炉子换位后仍可取回同一份食材。
3. 双人分工完成双食材菜，交换装盘顺序后再试。每份首次入盘归对应玩家，成功出餐只收盘一次。错菜和超时保留餐盘，连单奖励计入团队分。核对结算页及重开后的分数和工位。
4. 加工中暂停和继续，核对订单、加工、移位同步。检查选关、营业、暂停恢复、结算切换时的背景音乐，切到低音量和静音后恢复，确认能听清切配、取放、炉锅和订单提示。

## 交接与整理

- A 在最终合版纳入构建复现、Windows CI 及 `tools/check_a.sh` 后，补测 macOS 干净构建和双人键盘实机，核对编辑器存读及移炉。与 C 核对 README、环境文档和最终运行包的下载入口。
- 订单与音量规则见 [联调关卡说明](REVIEW_LEVELS.md)。该联调基线的正式单人局为 180 秒、双人为 150 秒，单人订单期限为双人的 1.3 倍，并按三张订单持续补位。音量读取本机存档，首次默认 60%。C 汇总流程、结算、测试和最终包。
- B 核对带配乐包沿用 `Resources/music/NOTICE.txt`，并与 C 复核图集和音效登记。旧的 `Resources/OrderCues/century-cucumber.png`、同目录同名旧 MP3，以及 `Resources/player/` 和 `Resources/workstation/` 的旧 OGG/MP3 是清理候选。当前运行代码使用正式成品图集和 WAV。A/C/B 按资源归属再核对构建检查和制备记录，确认后单独清理。
- 三人以最终提交更新 [课程清单](COURSE_CHECKLIST.md)，在报告里关联各自负责的源码、实际使用的 C++ 特性和验证证据。三人各准备约 90 秒的答辩内容，由 C 汇总 PPT、报告和程序包。
