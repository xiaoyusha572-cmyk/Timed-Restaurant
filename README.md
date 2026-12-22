# Timed-Restaurant · 限时餐厅

2026 年《程序设计范式》期末项目，选题二：限时餐厅（参考《胡闹厨房》），三人小组合作开发。

玩家在俯视角厨房中移动，按订单取料、加工、装盘并交付，在规定时间内达到目标分数。基础版本以单人完整游玩为目标。

本页对应 A 的 `feature/player-map` 个人审查版。可体验两图、双人、五料、双装盘台和动态烤炉。画面标为“五料试做 · 暂不结算”，五道新菜的个人计分须在最终联调版验证。见 [A 技术说明及审查](docs/A_FINAL_REVIEW.md) 和 [A 开发记录](docs/A_PLAYER_MAP_LOG.md)。

## 项目地址

登记表中的“项目 Git 地址”填写：

**https://github.com/xiaoyusha572-cmyk/Timed-Restaurant**

组员姓名和学号以课程组队登记表为准。仓库目前为私有，组员须接受协作邀请；课程查阅权限按老师或助教的具体要求提供。

## 基础功能目标

| 模块 | 计划实现的内容 |
| --- | --- |
| 角色交互 | 移动、墙体与工位碰撞、拾取放置；同时只持有一件物品；显示工位占用并反馈无效操作 |
| 食材与工位 | 至少 3 种食材；切配、加热、装盘三类工位及取料、出餐入口；区分加工状态，显示加热进度，支持烧焦及清理/丢弃 |
| 菜谱与装盘 | 至少 3 道有区别的菜；至少一道组合两种食材、一道依次经过两类工位；识别餐盘内容并显示订单所需做法 |
| 订单与计分 | 多订单独立倒计时；正确交付只结算一单；明确同菜多单匹配顺序；错单、烧焦和超时有反馈且不给正确交付分 |
| 关卡与流程 | 至少 2 张原创地图；关卡选择、暂停/继续、重开和结果界面；暂停同步冻结关卡、订单及加工计时 |

当前个人版支持同屏双人、动态烤炉、蒸制和关卡编辑。连续出餐奖励由 C 的订单模块负责。具体规则和验收项见 [课程要求清单](docs/COURSE_CHECKLIST.md)。

## 三人开发分工

| 成员 | 主要职责 |
| --- | --- |
| A | 双人输入、运动碰撞、交互目标和持物槽、地图与编辑核心、动态位置同步、角色及地图呈现、CI |
| B | 工程依赖、工位与食材生命周期、加工及记录、工位规则、食材反馈及音效 |
| C | 菜谱判定、订单、出餐及计分、统一时钟、选关与编辑器 UI、集成验收与打包 |

## 构建与操作

Windows 构建依照 [工作流](.github/workflows/windows-build.yml)。使用含 C++ 工具的 Visual Studio 18 2026、Win32、Python 3.12、CMake 4.3.1 和 Cocos2d-x 4.0。首次在干净的仓库根目录使用 PowerShell，保证 cmake 在 PATH 中。依赖脚本下载固定依赖并补齐模板资源。

```powershell
git clone https://github.com/cocos2d/cocos2d-x.git .ci/cocos2d-x
git -C .ci/cocos2d-x checkout e3438ed3fd10a304b7ca2cd3dad9b29fead818d2
python .github/scripts/prepare-cocos.py .ci/cocos2d-x
$sdk = (Resolve-Path .ci/cocos2d-x).Path
$py = (Get-Command python).Source
cmake -S . -B build-win32 -G 'Visual Studio 18 2026' -A Win32 '-DCMAKE_POLICY_VERSION_MINIMUM=3.5' '-DCMAKE_POLICY_DEFAULT_CMP0141=NEW' '-DCMAKE_MSVC_DEBUG_INFORMATION_FORMAT=Embedded' "-DPYTHON_COMMAND=$py" "-DCOCOS2DX_ROOT_PATH=$sdk"
cmake --build build-win32 --config Release --target KitchenGame -- /m:1 /nr:false
Set-Location build-win32/bin/KitchenGame/Release
.\KitchenGame.exe
```

Debug 需同步替换配置名与输出目录。分发时保留 DLL、Resources 和许可证。Mac 复核沿用已有 x86_64 工作区与模板资源，未核实干净克隆的一键 Mac 构建。

- 选关按 1 或 2，左右选择后回车进入，E 打开编辑器。
- P1 用 WASD 移动、E 交互。P2 用方向键移动、主键盘 / 交互。先朝向目标，长按交互只触发一次。
- P 暂停或继续，R 重开，Esc 返回。编辑器内 T 试玩、S 保存、L 读取，保存前确认当前存档可覆盖。
- 在装好 Bash 和 Clang 的 Mac 上运行 `bash tools/check_a.sh`。加 `SANITIZE=1` 开启地址和未定义行为检查。此命令不启动游戏。

## 获取与协作

接受邀请后，可以用 GitHub Desktop 克隆本仓库，或在已配置 GitHub 认证的终端运行：

```sh
git clone https://github.com/xiaoyusha572-cmyk/Timed-Restaurant.git
cd Timed-Restaurant
```

每位成员使用自己的账号和 Git 提交身份。日常流程为：同步 `main` → 创建功能分支 → 修改并验证 → Commit → Push → Pull Request → 队友检查后合并。具体步骤见 [协作说明](CONTRIBUTING.md)。

## 仓库内容

```text
README.md                     项目介绍与当前状态
CONTRIBUTING.md                三人协作步骤
docs/COURSE_CHECKLIST.md      课程验收与提交清单
docs/ENVIRONMENT.md           环境验证范围与工程接入记录
docs/SOURCES_AND_AI.md        第三方来源和 AI 辅助记录
.github/pull_request_template.md  合并请求填写模板
```

源码在 Classes，资源在 Resources，接口测试在 tests。引擎与第三方依赖单独准备。

## A 模块复核

在仓库根目录运行 `bash tools/check_a.sh`。支持 Clang 和相应运行库的环境可再运行 `SANITIZE=1 bash tools/check_a.sh`。十组测试覆盖 C++ 逻辑，不启动引擎。场景回调、真实键盘及声音另做窗口验证。

- [源码审查与测试证据](docs/A_FINAL_REVIEW.md)
- [个人答辩与现场演示](docs/A_DEFENSE.md)
- [AI 辅助开发模块索引](docs/A_AI_INDEX.md)

## 引用与提交材料

项目按课程要求保留成员贡献记录，最终提交源码、可执行程序及所需资源、项目文档，并参加答辩。使用第三方代码和素材时登记来源、用途及许可；AI 生成内容按课程要求登记并保存相关对话，详见 [来源与 AI 记录](docs/SOURCES_AND_AI.md)。

课程验收以课程组发布的《2026 年程序设计范式期末项目说明》和后续通知为准。引擎学习参考 [Cocos2d-x 中文手册](https://docs.cocos.com/cocos2d-x/manual/zh/)。
