# Windows 自动构建

本工作流以 PR #2 的 `HANDOFF.txt` 和 `CMakeLists.txt` 为依据。初始验证分支从 B 的 `57c89d5c8c5e872a756219e9910c1004b84f0e8e` 创建，不合并、不修改 B 的分支，也不修改 `main`。CI 变更 PR 暂以 `setup/kitchen-baseline` 为目标，因此只展示 CI 增量；团队审阅、决定 PR #2 的合并顺序后，再安排 CI 的合入。

## 构建环境

| 项目 | 配置 |
| --- | --- |
| 系统 | GitHub 标准托管 `windows-2025-vs2026`，不使用付费大型 runner |
| 编译器 | Visual Studio 18 2026，镜像提供的 MSVC；具体版本保存在构建日志 |
| 构建工具 | CMake 4.3.1，使用 Python 包固定版本安装 |
| Python | 3.12 |
| 架构与目标 | Win32 / KitchenGame / Debug、Release |
| 引擎 | 官方 `cocos2d-x-4.0`，提交 `e3438ed3fd10a304b7ca2cd3dad9b29fead818d2` |
| 预编译依赖 | 4.0 的 `external/config.json` 指定 `metal-support-22`，固定提交 `14040dbbcc14c12e5783c43003d9e5890c82de26` |

保留 HANDOFF 中的 CMP0141、Embedded 调试信息、最低策略版本 3.5 和 `/m:1 /nr:false` 参数。C++ 标准沿用项目与引擎配置，不额外强制升级。镜像会更新，日志中的实际工具集版本应与 B 的本机环境区分。

官方旧版 `download-deps.py` 使用 Python 2。准备脚本改用 Python 3 标准库获取同一份官方依赖，不运行旧下载器、不安装 Cocos 控制台，也不需要 Python 2。模板 `Resources` 和 `proj.win32/res` 从固定的 4.0 引擎恢复，只补缺失文件，保留团队已提交的资源。依赖保留在临时构建目录，不上传至仓库。

## 三人协作与验收

1. 工作流所在分支每次 push、PR 创建或更新会自动检查；合入团队主线后，各成员从主线创建功能分支即可共用。工作流支持手动运行，但 GitHub 的手动运行入口需要该工作流先存在于默认分支。
2. 在 Actions 的 `Windows build` 查看 Debug、Release 两项结果。PR #2 目前没有这份工作流，不能把独立 CI 分支的结果当作 PR #2 已有必需检查。
3. 两项成功后，从运行页面下载 `KitchenGame-Win32-Debug` 或 `KitchenGame-Win32-Release`。解压整个包，保留 DLL、Resources 和 licenses；不要只取 exe。
4. 失败时下载对应 `Windows-build-logs-*`，包含配置日志、编译日志、MSBuild 二进制日志和 CMake 诊断。产物保存 7 天。
5. 云端检查编译、链接及关键资源存在性；不自动启动 GUI，不代表玩法已通过。Windows 成员仍需手测上排 1 上炉、未熟不能装盘、约 3 秒熟后按 2 装盘、约 6 秒烧焦后按 2 清理。

新增 `.cpp` 后应在 `CMakeLists.txt` 登记，新增第三方库需同步更新获取步骤和来源记录。macOS 4.0 构建不在此 Windows 工作流的验收范围内。

## 权限与费用边界

工作流只有 `contents: read`，不使用密钥、不自动合并、不自动发布。重复提交会取消同分支旧任务，单项超时 45 分钟。仓库为私有，Actions 可用额度与账户账单需要仓库拥有者在 GitHub 设置中核对；连接器不能读取账户账单或 Actions 管理设置。不得把未读取到额度误写为“免费无限量”或“额度足够”。

## 验证记录

2026-12-05：核对 PR #2 未合并、main 仍为 `1b6c4ff`；从 B 的已提交工程开始配置。最终 Windows 云端执行结果以本 PR 检查与 Actions 运行链接为准，不能仅凭 YAML 创建成功认定通过。

上游说明：[Windows runner 列表](https://github.com/actions/runner-images#available-images)、[VS 2026 镜像软件](https://github.com/actions/runner-images/blob/main/images/windows/Windows2025-VS2026-Readme.md)、[4.0 依赖配置](https://github.com/cocos2d/cocos2d-x/blob/cocos2d-x-4.0/external/config.json)。

2026-12-06 交接：成员 A 确认队友均可登录并访问仓库。A 分支 feature/player-map 已触发 [Windows 自动构建](https://github.com/xiaoyusha572-cmyk/Timed-Restaurant/actions/runs/47523548747)，基线 30a79ab 的该次运行成功。评审后续改动时请核对运行记录中的分支与提交号。
