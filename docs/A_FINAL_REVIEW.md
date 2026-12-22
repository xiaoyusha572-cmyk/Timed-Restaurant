# 限时餐厅 · A 个人源码审查与技术说明

基线为 feature/player-map 的 7d6e2da，另含本地编辑器行宽修复与场景拆分。课程依据为《2026 年程序设计范式期末项目说明》第 1 页、第 2–3 页选题二、第 4 页第 4、5 节。报告只覆盖 A 的实现及交接边界。

## 01 ｜ 我的职责与证据

我负责把两名玩家的输入变成合法的移动和工位请求，并让地图、碰撞、持物、角色动画和编辑器使用一致的位置。工位和食材状态由 B 维护。C 负责订单、交付、计分、统一计时和页面流程。A 只接收判定并更新自身状态。

### 对照老师的五项基础功能

| 课堂检查 | A 负责的证据 | 尚需共同核对 |
| --- | --- | --- |
| 角色交互 | PlayerControls、PlayerHands，碰撞与拒绝后保留物品 | 两人同时抢同一工位的真实键盘顺序 |
| 食材与工位 | 两图五处供料，按编号注册与寻址 | B 的加工、烧焦、清理及进度反馈 |
| 菜谱与装盘 | 两个独立盘位，返回、换盘和持物限制 | B 的加工记录和 C 的组合菜判定 |
| 订单与计分 | 出餐点 10 调用 SubmitHeldPlate，拒绝时持盘 | C 的多订单、同菜顺序、超时及个人分账 |
| 关卡与流程 | 原创双图、加载、重开复位、移炉同步 | C 的暂停、结算、返场与单人完整一局 |

### 原创地图如何改变协作

中央岛台中部有 4×2 柜体，玩家可以分走上下两条路线。错位通道在 x=5 留出 y=2 的缺口，形成交会点。这里采用左下角为原点、从零计数。两图都能展示出入口、旧格释放和工位位置变化。

课程选做项目中，A 展示双人协作、动态工位的空间同步和关卡编辑核心。蒸制、团队连单分别请 B、C 说明。基础版仍须验证单人从开始到结算，不能用双人演示代替。

## 02 ｜ 从按键到持物槽

### 一次 P2 交互经过哪些对象

1. InputProbe.cpp 把主键盘斜杠映射为 Player::Two 和 Action::Interact。DualInput::Set 只在按下沿加入请求。松开再按才能再次入队。
2. PlayerControls::Aim 用角色脚下位置和最后朝向生成 PlayerAim。InteractionCell 优先检查中心通道，必要时再检查脚印覆盖的相邻通道。
3. station_actions.cpp 的 InteractAt 调用 PlayerHands::Interact。KitchenMap::StationInFront 将站位格与朝向解析为工位编号。没有目标时不调用工位。
4. 普通工位交给 B 的 TryInteract。出餐点交给 C 的 SubmitHeldPlate。只有返回接受时才写回手中的物品编号。编号 0 表示空手。
5. ChefView 从结果更新动作与挂点。高亮只表示当前有交互目标。是否允许放入仍由工位判定。

### 用两个餐盘解释失败处理

假设 9 号台放着黄瓜盘，12 号台放着皮蛋盘。P2 先取走 12 号台的盘，再对 9 号台交互。返回占用时 P2 保留原盘，9 号台内容不变。放回 12、确认空手，再取 9 才能换盘。玩家拿走餐盘并不改写先前的装盘人。

| 现象 | 查哪里 | 预期 |
| --- | --- | --- |
| 长按只触发一次 | DualInput::Set | 同一次按下不会重复入队 |
| 前方没有工位 | InteractionCell、StationInFront | 不调用 B，持物不变 |
| 工位为空或已占用 | StationReply、StationActionFeedback | 识别到工位，拒绝后保留持物 |
| 暂停、失焦或重开 | Clear、SetPaused、Reset | 清除旧输入，重开还需清持物并复位地图 |

输入按游戏线程实际收到的事件顺序处理，不保证两人同时按键时总由 P1 优先。复核见 player_motion_test、player_map_contract、station_actions_test。

## 03 ｜ 封装、所有权和 C++ 选择

### 为什么不为两名玩家各建一个子类

两人使用相同运动规则，差异是键位、服装和朝向。SessionState 组合 PlayerControls、PlayerHands、KitchenRound 和两个 ChefView。这样 MovePair 可以同时读两人的上一帧，避免先更新者影响另一人。规则不同且确实需要通过同一接口替换实现时，才值得增加虚接口。

| 指定特性 | 使用位置 | 解决的问题 |
| --- | --- | --- |
| STL 容器 | DualInput 的 array 和 vector | 固定键位常数时间查询，可变请求按到达顺序消费 |
| 函数模板 | PlayerHands::Interact 的 StationHandler | 同一段持物提交规则可接游戏回调和测试替身，编译期绑定 |
| 运算符重载 | KitchenMap.h 的 Cell 相等比较 | 统一出生点、脚印查找和预览缓存所需的坐标相等语义 |
| 迭代器与算法 | KitchenMap::Create、MoveStation | 排序后检查重复工位，按编号查找源格，再写入新位置 |
| C++11 资源管理 | unique_ptr、shared_ptr、lambda | 地图构造失败返回空指针，视图独占，场景回调共享同一会话 |

### 谁拥有资源，引用何时失效

KitchenMap::Create 先验证尺寸、工位唯一性和出生点，再返回独占指针。场景把返回值转为共享指针，供移动、交互和重开回调共用。重开覆写地图内容，不能跨重开保存内部元素引用。

ChefView 不可复制。Cocos 节点树持有精灵，视图借用节点，场景退出后不再访问。mac_game_keys.mm 在退出回调里移除事件监听并恢复原视图类。Objective-C 运行时适配只用于 Mac 输入，不列作个人 C++ 继承证据。

vector 扩容会使旧引用和迭代器失效。TakeRequests 用 swap 移交队列，按返回的局部容器遍历。MoveStation 只赋值、不扩容。positions() 的引用在成员更新后仍指向同一数组，因此求动画位移前必须复制上一帧。

## 04 ｜ 碰撞和动态工位

### 为什么走到边角还能操作

每格 40 个逻辑单位，脚印半宽 10。移动速度每秒 80，方向向量先归一化。先横向再纵向扫描走过的格边，遇到障碍限制该轴，保留另一个方向的滑动。跨 k 个格边耗时 O(k)，避免长帧只检查终点导致穿墙。

脚印按左闭右开区间取格。3×3 测试图中间是 7 号炉。玩家在 (90,80) 向左，脚印仍覆盖炉子的行。移至 (90,91) 后完全错开，不能再操作。画面可见的厨师帽和箭头不参与碰撞。

### 两人相向行走为什么不会穿过

MovePair 对两位厨师使用同一帧输入，按横轴再纵轴限制相向位移。两人组合碰撞轮廓为竖直胶囊。纵向中心差不超过 18 时横向留 21，超过后按圆弧缩小，纵距达到 39 时可自由通过。相邻格中心相隔 40。LimitApproach 按靠近的位移比例分摊可走距离，静止者不会被推走。长帧拆成每人最多走 5.25 个单位的小步，避免横竖交叉时一步跨过路口。正常帧只做一次分轴计算。

同一行从 x=60 和 180 相向走 2 秒，停在约 109.5 和 130.5。交叉测试交换玩家并覆盖四种方向和四种帧率。碰撞依据身体间距，帽子、箭头和手持物仍可能局部遮挡。沿未受阻方向可以继续走开。

### 炉位为什么能动而食材不丢

B 维护加工与移位请求，C 提供局内有效秒数。A 的 StoveCue 只负责显示。默认周期 12 秒，提前 2 秒预警。目标 T 平时可通行。UpdateStove 收集双方脚印，调用 BeginRelocation、MoveStation 和 FinishRelocation。受阻时原位不变，待后续重试。

成功时交换字符 7 与 T，释放旧格，重新同步绘制挂点。工位编号始终是 7，食材仍由 B 按原工位管理。MoveStation 用顺序查找定位源格，时间 O(N+F)，N 为格数，F 为两人脚印格数。只有发生请求才查找，无须为 72 格地图再维护一份易失步的索引。

## 05 ｜ 地图编辑与算法取舍

### 从文本到可玩的地图

review_levels.h 解析 12 列、6 行的文本。文件从上往下，地图从下往上，转换为 row = 5 − y。地图内部以 −1 表示墙、0 表示地面、正数表示工位。出生点与 T 在运行时可行走。

| 标记 | 解释 |
| --- | --- |
| A、B | P1 和 P2 出生点，不得重合 |
| 1、2、3、5、C | 排骨、茄子、贝贝南瓜、皮蛋、黄瓜，C 对应 11 |
| 4、6、7、8 | 蒸锅、砧板、烤炉、垃圾桶 |
| 9、P、S、T | 装盘台 9 和 12、出餐点 10、备用炉位 |

### 为什么出生点预览可以一次算出

layout_detail::Analyze 对每片可通行区域做四邻域 BFS。入队立即标记，每格最多入队一次。用位集记录该区域能接触的工位，能接触全部所需工位才标为合格。两个出生点都要合格。不能只检查 P1，也不能只检查两人相互可达。

AnalyzeRoute 再把炉子放到备用位置计算一次，取两个合格集合的交集。移动出生点不改变道路，固定另一名玩家后即可筛出全部候选空格。移动工位会改变道路，PreviewMove 仍逐格试放并完整验证。缓存比较源格及草稿内容，修改墙体后不会复用旧结果。

单次 BFS 时间 O(V+E)，辅助空间 O(V)，V 是格数，E 是相邻边数。完整构建还要用 O(S log S) 检查 S 个工位是否重复。普通工位最坏需对每个空格重新构建。缓存命中也要比较草稿并返回结果，不能宣称整个预览恒定耗时。

### 终审修复的真实反例

原先 Contains 只判断坐标范围。如果调用方绕过文件读取、直接构造 13 列草稿，在 (11,4) 放墙也会成功。过短的行还可能导致越界。现先验证实际目标行宽，读取文件时也逐行拒绝错误宽度。空行、3 列和 13 列均有回归测试。合法草稿仍允许临时封路，Build 和 Save 必须拒绝不可玩布局。Load 通过临时副本验证后才替换原草稿。

## 06 ｜ 源码审查结论与复核

### 按文件核查

| 路径（Classes 下） | 结论与对应检查 |
| --- | --- |
| Player/DualInput.h、player_controls.h | 暂停清空、失焦不漂移、按下沿去重。player_motion_test |
| Player/player_motion.h、player_interaction.h | 脚印与单槽持物分离，拒绝不覆盖。player_map_contract |
| Player/station_actions.h/.cpp | 只提交成功回复。两图双向持盘拒绝和换盘见 station_actions_test |
| Player/InputProbe.h/.cpp、mac_game_keys.h/.mm | 输入映射与场景回调。仍是与 C 的接合处，须复测焦点及回调解绑 |
| Player/chef_pose.h、kitchen_view.h/.cpp | 动作受有效时间控制，插画不改碰撞。chef_pose_test |
| Map/KitchenMap.h、stove_route.h | 同一编号移动，拒绝后地图不变。stove_route_test |
| Map/review_levels.h、review_level_editor.h | 两端可达、坏档保留草稿。review_levels_test、editor_preview_test |
| Map/layout_view.h/.cpp | 缩略图与实图共用布局。menu_layout_test 查布局，像素遮挡仍需目测 |

### 可复核结果

Apple Clang 21、C++11、Mac Debug，运行 bash tools/check_a.sh，或使用 SANITIZE=1 bash tools/check_a.sh。修复后开启 AddressSanitizer 与 UndefinedBehaviorSanitizer，十组全部通过，包含上表八组和 food_station_contract、order_flow_contract。测试脚本启用断言，独立于游戏窗口。Mac 游戏也已重新编译。

B 的 food_station_contract.cpp 有 4 处 scheduledOrders 缺省初始化警告。Mac 链接器提示部分引擎静态库缺平台元数据。这些警告未阻止构建。未代改 B 的代码。Windows 两配置通过的证据对应 [7d6e2da](https://github.com/xiaoyusha572-cmyk/Timed-Restaurant/actions/runs/50727213232)，未覆盖本地 P0 修改。

### 场景拆分与回归范围

AttachInputProbe 保留节点创建和回调装配。InstallInputListeners 绑定事件，DisplayPlayers 更新手持文字，MakeRoundRefresh 创建界面刷新回调，RefreshProcessing 更新加工提示。UpdateStoveFeedback 处理移炉反馈，AdvancePlayers 推进移动，PlayMovementSound 映射音效。函数只在当前文件使用，没有新增继承层次。

每帧先推进局内时间，有效时先用移动前的位置校验移炉，再更新反馈和玩家。AdvancePlayers 必须复制更新前的位置。若改成引用，移动后前后位置会指向同一份数据，影响脚步和受阻判断。异步回调按值持有共享会话，普通函数按引用借用。场景节点指针随场景使用，不交给这些辅助函数释放。

Mac 已打开个人版并进入中央岛台。十组逻辑测试不编译 InputProbe.cpp。还要在空地分别用 D、方向键移动，按 P 暂停并松开移动键，再按 P 确认没有漂移。面向供应点按 E 或 / 取料，按 R 检查清手与复位，Esc 返回后重新进入，确认单次操作没有重复触发。

### 尚未关闭的风险

以共同祖先对本地文件和 C 的 ad57ad4 执行 git merge-file -p。InputProbe.cpp 存在四处冲突，review_level_editor.h 和 editor_preview_test.cpp 可自动合并。此检查仅覆盖三个文件。整合时逐段保留 C 的订单界面、时钟和结算，核对 A 的按键清理、移动前后位置、音效和移炉时序。避免重复注册监听或每帧推进两次。

个人版顶部显示“五料试做 · 暂不结算”。接口测试中的旧菜分数不作为五道新菜的完整验收。旧试合并曾在 InputProbe.cpp、level_scenes.cpp 冲突，最终版本须重新合并核查。旧存档可缺部分新工位，最终发单前还需与 C 核对所需工位是否齐全。

## 07 ｜ 交付与贡献核对

### 从 Git 记录定位个人工作

| 提交 | 可现场打开的证据 |
| --- | --- |
| 781d4ad、da05684 | Windows 工作流、双人键盘输入与地图查询 |
| 626dbf7、292e91a | 移动、碰撞、持物及炉角识别 |
| 30deaba、a08a1ee | 原创关卡、编辑核心和动态炉位 |
| b3614c6、e8f5870 | 五处供料、双装盘台、P2 键位调整 |
| 33a8105、2d5d273 | 双厨动作、连通性预览和控制器拆分 |
| cff5271 | 待机、昼夜光影、双人角标和移炉反馈 |
| b19fe0a、afbc61a | 两图插画、持物比例、移动和工位音效 |
| 080abc4、7d6e2da | 交叉移动、长帧细分及胶囊碰撞边界 |

在个人分支运行 git log --no-merges --author=Shirley --oneline 7d6e2da，可定位 31 条非合并记录。再用 git show 2d5d273 或 git show cff5271 查看代码和测试。提交次数不等于有效代码比例，也不代表所有共同文件都由 A 编写。本地终审补丁尚无提交号。

### 复现与交接

工程入口为仓库 README.md。Windows 构建以 .github/workflows/windows-build.yml 为准，依赖脚本为 .github/scripts/prepare-cocos.py。工作流会构建并核对程序及部分资源，不会代替双人实机操作或十组接口测试。打包要随程序保留 DLL、资源、素材许可和引擎许可。

### AI 及素材记录

AI 协助范围包括输入与地图实现、角色绘制、测试、审查和文档。对应文件见第 06 节及 [AI 索引](A_AI_INDEX.md)及 docs/A_PLAYER_MAP_LOG.md、docs/SOURCES_AND_AI.md。Kenney 贴图与许可保留在 Resources/atelier/kenney。课程要求另附相关原始 AI 对话，本报告只作索引，不能替代对话原件。

提交前补齐姓名学号、团队实验报告、个人工时及贡献核对、最终分支和验收记录。三人同版复验单人完整一局、双人两图、同菜多单、失败不扣盘、计分、暂停及结算。不要把未运行的场景写成已通过。
