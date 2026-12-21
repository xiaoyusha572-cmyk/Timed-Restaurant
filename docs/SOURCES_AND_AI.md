# 来源、许可与 AI 辅助记录

A 后续的角色、地图和交互修改见 [A 模块开发与复核记录](A_PLAYER_MAP_LOG.md)。

## 课程与玩法参考

- 课程要求：《2026 年程序设计范式期末项目说明》，选题二“限时餐厅（参考《胡闹厨房》）”。课程文件由组员按课程渠道取得。
- 引擎学习：[Cocos2d-x 中文手册](https://docs.cocos.com/cocos2d-x/manual/zh/)。
- 玩法参考：课程列出的《胡闹厨房》及 Cooked Over；参考不代表获得其源码或素材的使用许可。

## 第三方内容登记

| 内容 | 来源 | 用途 | 许可与仓库状态 |
| --- | --- | --- | --- |
| Cocos2d-x 3.17 | https://github.com/cocos2d/cocos2d-x/tree/cocos2d-x-3.17 | 游戏引擎 | 引擎采用 MIT 许可，保留上游许可；引擎源码本次未上传 |
| v3-deps-142 | https://github.com/cocos2d/cocos2d-x-3rd-party-libs-bin/tree/v3-deps-142 | 引擎配套依赖 | 各组件许可分别核对、保留，不能一概按引擎许可处理；本次未上传 |
| 图片、字体、音乐与音效 | 待选择后登记具体作者及链接 | 游戏资源 | 添加前核对分发条件并记录资源路径；当前无新增游戏资源 |

正式引入第三方内容时补充：具体文件或目录、版本、作者/链接、用途、许可证位置、是否需要署名。团队原创代码与第三方源码分目录保存。

## AI 辅助记录

| 日期 | 涉及文件或模块 | 辅助内容 | 当前记录 |
| --- | --- | --- | --- |
| 2026-12-05 | README、CONTRIBUTING、docs、PR 模板、Git/编辑配置 | 根据课程说明和现有仓库状态起草基础文档及配置 | 由 Codex 辅助生成；需由小组核对并随项目实际进度更新 |
| 2026-12-05 | 本机独立 Cocos 3.17 环境 | 安装验证、Mac 兼容补丁和独立示例配置 | 相关文件未随本次仓库基础文档提交；后续引入工程时登记具体路径与补丁 |

日期为本次整理登记日期。原始安装过程见组员保存的相关对话；此表不是完整对话记录。

后续使用 AI 生成游戏代码时，每项记录实际生成日期、负责成员、对应文件或模块、验证方式、相关对话记录位置。按课程要求在期末提交涉及 AI 生成代码的相关对话，负责成员须能解释实现。

## Windows 4.0 自动构建（2026-12-05）

- 引擎与模板资源：官方 Cocos2d-x 4.0，`e3438ed3fd10a304b7ca2cd3dad9b29fead818d2`；模板图片、字体与图标由 CI 按需恢复，保留上游 licenses。
- 预编译依赖：官方 `metal-support-22`，`14040dbbcc14c12e5783c43003d9e5890c82de26`，依据 4.0 的 external/config.json 获取；保留各组件许可，不能一概按引擎 MIT 处理。
- GitHub 官方 actions/checkout、setup-python、upload-artifact 均固定到已核对的提交。
- Codex 辅助：`.github/workflows/windows-build.yml`、`.github/scripts/prepare-cocos.py`、`docs/WINDOWS_CI.md` 及环境记录更新；核对 HANDOFF 与上游依赖、执行 Windows 云端构建。最终结果以 Actions 记录为准。相关对话为本次“检查 PR #2 并配置 Windows GitHub Actions”，由负责成员保存导出，期末按课程要求提交。

A 第一阶段本地审查稿：Codex 辅助设计与实现 Classes/Player、Classes/Map/KitchenMap.h、AppDelegate 输入测试入口、tests/player_map_contract.cpp 及配套文档。保存本次“限时餐厅”项目对话；按实际确认版本补充个人审查与实机验证结果。
本次由 Codex 辅助重构地图创建、输入诊断与测试，并补充每次提交的 OOP/STL 审查流程。

第二阶段首个本地审查点：Codex 辅助实现 player_motion.h、输入观察窗口中的双角色移动和 player_motion_test.cpp。按运行时开关独立进入验收场景。人物位移、斜向速度和显示边界已通过本地断言，Mac Debug 编译通过；双人键盘操作待成员实测。
第二阶段碰撞审查：Codex 辅助把 KitchenMap 接入移动测试场景。按 X/Y 轴扫描脚部跨过的格边，阻挡后沿另一轴滑动；玩家覆盖格与动态工位查询复用同一半开区间。player_motion_test.cpp 覆盖长帧、双向碰墙、贴墙滑动、地图边界和工位换位。Mac 编译和自动断言通过，碰撞窗口待人工验收。

Codex 辅助实现 player_interaction.h 的独立持物状态、面向工位查询与同步请求/结果处理。player_motion_test.cpp 使用测试处理器覆盖无工位、两人争抢时一次成功、拒绝保留持物与放回清空；真实键盘到 B 工位的连线待联调。

2026-12-08：Codex 辅助将 A 的键盘交互接入 B 的真实工位接口，显示具体操作反馈，并修正炉角侧向覆盖的交互判定。玩家持物仅在工位接受请求后更新。用户在 Mac 实机确认双人取料、跨玩家取餐、重复取餐被拒、装盘和无效操作保留餐盘。

2026-12-11：Codex 辅助实现 C 第二阶段的菜谱查询、局内定时出单、10 号出餐点、统一计时和重开复位。涉及 Classes/OrderFlow、双人联调场景及订单契约测试。对话由 C 保存。

Codex 辅助实现原创联调地图、可达性校验、关卡目录与流式编辑器核心，并补充地图边界和编辑保存加载测试，见 REVIEW_LEVELS.md。

2026-12-15：C 使用 Codex 辅助实现选关、编辑和试玩界面、连单奖励与结算，并补充两张图的出餐测试。涉及 Classes/OrderFlow、Classes/Player/InputProbe.cpp、游戏启动入口和测试。Windows 上使用 Cocos 模拟输入检查了界面流程，双人键盘操作待小组复测。

### 2026-12-16 A 角色与地图反馈
Codex 辅助设计、实现并检查 Player/InputProbe.cpp、Player/chef_pose.h 和
tests/chef_pose_test.cpp。厨师、方向箭头和边缘由 DrawNode 绘制，无外部素材。
WalkCycle 封装单人步幅，按碰撞结算后的实际位移推进。场景持有节点，
ChefView 仅借用。固定两人的 std::array 下标访问 O(1)，无扩容失效，
场景销毁后不得继续使用节点指针。目标框只表示空间命中，不判定加工许可。
Mac Debug 中已观察中央岛台双人对准不同供料点及 P1 取番茄。

### 2026-12-17 A 动态炉位联调
Codex 协助修改 Map/review_levels.h、Player/InputProbe.cpp，新增
Map/stove_route.h 和 tests/stove_route_test.cpp。基于 C 4a2cf0e 增量套用
B 6ff6767。4 蒸锅、8 垃圾桶、7 炉子，T 是可走的备用炉位。
每 12 个有效秒尝试交换 7/T，受阻后下一有效帧重试。两种布局分别做
可达性校验。旧版不含 4、8、T 的存档保留固定炉子。

2026-12-16：C 使用 Codex 辅助对接 B 的蒸制接口，涉及 Classes/OrderFlow 的菜谱、订单和界面，Classes/Player/InputProbe.cpp 的工位提示，Classes/Map 的可选工位和 tests/order_flow_contract.cpp。用 Windows 自动测试和 Cocos 模拟输入检查蒸制与出餐。

C 使用 Codex 辅助合并 A 的动态炉位和厨师显示，调整 AppDelegate.cpp 的桌面窗口、界面提示和旧地图垃圾桶兼容处理。

## A 模块 P0 优化（基于 b3614c6）
Codex 辅助审查及修改的文件、设计取舍、对照数据与人工复验步骤见 A_P0_REVIEW.md。对话索引为“开始按照你说的优先完成P0的源码审查和优化”。保留原对话供期末提交，此索引不能替代完整记录。

双人擦肩修正（AI 辅助）：根据装盘台下方 D 键受阻实测，在 Player/player_motion.h 使用直径 16 的圆形身体投影限制接近，沿用地图足迹与逐轴扫掠。tests/player_motion_test.cpp 覆盖窄道擦肩、正面相遇、斜向接触和退让。

持物与工位挂点（AI 辅助）。Player/chef_pose.h 计算棋盘局部坐标，kitchen_view.h/.cpp 由场景节点管理生命期，InputProbe.cpp 在交互、复位及地图重绘时同步。tests/chef_pose_test.cpp 检查四向偏移和边界格心。仅供定位的黄点由环境变量 KITCHEN_ANCHOR_PREVIEW 开启。

A 视觉审查版基于 776b392。AI 参与角色矢量绘制、场景素材生成、选关及编辑器、交互提示、Mac 退出排查与回归验证。模块、原稿、分工和限制见 docs/A_ART_REVIEW.md。

A+B 联调。AI 协助整合 d7f4fba 和 cc62cbc，处理 InputProbe.cpp、level_scenes.cpp 的显示冲突与 Mac 按键映射，核对移炉前后挂点。验收范围见 A_ART_REVIEW.md。

### A · 中央岛台午市二轮
依据团队暖色厨房草稿，使用 OpenAI 图像生成辅助制作 Resources/atelier 内的 noon.png（日间地面）、island.png（岛台）、noon_trim.png（窗框与边柜）。工位底座由 art/paint.mjs 输出 surrounds.svg，再导出 surrounds.png。level_scenes.cpp 负责布局和分层，InputProbe.cpp 保留夜间边缘绘制。工位状态、食材与音效沿用 B 的实现。

### A · 手绘双厨试版
Resources/atelier/portraits.png 由 OpenAI 图像生成辅助制作，按两行三列排列，每行从左到右为正面、侧面、背面。kitchen_view.cpp 复用侧面镜像，按实际行走步幅调节鞋子和身体位置。场景节点持有精灵，ChefView 仅借用，关卡退出时随场景释放。原碰撞体、工位判定和持物坐标不变。

2026-12-19：C 使用 Codex 辅助接入五道菜、按图发单、逐份计分、联调文字和自动测试。菜谱与分值来自 12 月 20 日收尾分工，基线为 feature/player-map 的 12a494b 源码包。

2026-12-19：C 使用 Codex 辅助制作订单卡和矢量菜品示意图，接入教学、菜谱、暂停、计时、个人分及关卡纪录。用临时 Cocos 测试场景检查 960×720 渲染与暂停恢复。

2026-12-19：C 使用 Codex 辅助进行两关自动路线计时、星级与接力提示开发。Resources/OrderCues 的 7 个 MP3 为本项目用正弦波、衰减包络和随机噪声合成的短音，经 FFmpeg 编码，未使用采样素材。Windows 使用系统 WinMM 播放，其他平台使用 Cocos AudioEngine。订单音量独立控制，后续由 B 核对统一音频接口。

2026-12-19：C 使用 Codex 辅助同步 feature/player-map 的 776b392 源码包。保留 A 的持物节点，将蒸烤进度挂到 4、7 号工位，调整组合装盘提示、结算分栏和 2 秒订单反馈。

C 使用 Codex 合入 B 的 d7f4fba 工位反馈，更新订单预警、顶部提示框。Windows 用 FFmpeg 从 B 的 OGG 转码生成同名 MP3 副本，沿用 WinMM 播放。其他平台保留原版 OGG。

C 使用 Codex 辅助在 feature/player-map@f0428dc 上整合五菜联调版。保留 A 的场景、角色与动作提示、B 的工位状态和音效。C 增加逐份分账、团队连单、超时卡和结算反馈。对话索引为“同步下来，按她的要求做这个”。

C 使用 Codex 辅助同步 feature/player-map@cff5271。接入角色控制和地图预览接口，整理开场说明、出餐提示与关卡纪录，在两张地图验证双装盘台换盘和分账。

C 使用 Codex 辅助调整开场、后厨指南、音量控制、订单截止判定和星级反馈。订单与菜谱中的烤排骨、烤茄子、蒸南瓜复用 B 的 food_art/plated.png，皮蛋拌黄瓜取自组内 C 素材审核页的生成图集。按键、一星和结算提示音来源见 Resources/OrderCues/CREDITS.txt。
