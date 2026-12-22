# A 模块开发与复核记录

## 基于 33a8105 的双人控制和地图绘制拆分

AI 辅助范围为分析与 C 的重叠文件、拆分 A 的代码、补测试和复核。本页末尾收录 A 自 e8f5870 之后追加的历史记录。个人分支不引入 C 的五菜订单与分账实现。

### 接口与所有权

- Player/player_controls.h 中的 PlayerControls 按值持有 DualInput、位置及朝向。两名玩家共用原来的 MovePair 碰撞算法。Advance 前复制上帧位置供动画比较，避免引用同一数组导致位移变成零。Aim 返回交互时刻的站位格和朝向，地图只在本次调用期间借用。
- Player/InputProbe.cpp 负责系统按键映射、场景回调和交互分发。失焦调用 Clear，保留朝向。暂停清空按键与排队请求，重开 Reset 恢复出生点和朝向。PlayerHands 仍独立管理持物。C 可在 InteractAt 的调用处接出餐反馈，不需要改控制器。B 仍负责站内状态。
- Player/DualInput.h 只新增暂停状态的只读访问。StationCenter 从 chef_pose.h 移至 player_motion.h，控制器无需依赖动画。没有新继承关系，双人共享碰撞约束，没有可互换的控制器子类型。
- Map/layout_view.cpp 和 .h 提供地图预览、场景背景、工位底图及标题。无状态绘制函数接收布局，节点归父节点管理。OrderFlow/level_scenes.h 保留原调用入口，level_scenes.cpp 保留选关按钮和文字。CMakeLists.txt 登记新文件。画面继续复用原有文字和面板工具。
- 固定大小的 std::array 没有扩容失效问题，位置引用随控制器销毁失效，更新后内容会变化。输入队列使用 vector，入队均摊 O(1)，扩容可能使引用失效，TakeRequests 交换所有权后按原顺序消费。移动检测开销与跨越的格数有关。地图按行列遍历，耗时 O(宽 × 高)，只在创建或重绘时执行。

### 复核方法

从项目根目录运行，使用已配置的 Mac 构建目录。

```sh
cmake --build ../build-ab-review --target KitchenGame --parallel 6
bash ../ab-test.sh
git diff --check
for t in player_motion_test station_actions_test; do
  clang++ -std=c++11 -Wall -Wextra -pedantic -fsanitize=address,undefined -IClasses \
    tests/$t.cpp Classes/Player/station_actions.cpp Classes/FoodStation/food_station.cpp \
    Classes/OrderFlow/order_flow.cpp -o ../check-$t && ../check-$t
done
```

上述目录和批量测试脚本属于本机工作区。单项编译命令直接使用仓库源码。player_motion_test 检查同步移动、碰墙、朝向、重复按下、请求顺序、暂停、失焦和复位。station_actions_test 在两图检查双向持盘拒绝、空手换盘、盘号和原始装盘人。测试须启用断言。

未修改 C 的分支。共同基线上的历史冲突仍要在最终整合时逐项审查。新版本不沿用上次 Windows 构建结论。

本轮结果：沿用本机工具与引擎，Mac Debug 构建成功，10 组接口测试通过，两项专项检查均通过。独立测试程序模拟按键，截图确认 P2 取排骨、重开、返回选关和进入夜市。Mac 日志有旧静态库平台标记和 GLFW 显示服务警告，验收版已启动并确认窗口可见。真实键盘、编辑器手动操作和 Windows 待验。

## 历史记录

### A · 午市与灯笼夜市美术联调（基于 e8f5870）

- 参考 Steam 上 PlateUp! 的厨房可读性和 Unpacking 的生活物件细节。未打包其他游戏的图像、角色、音乐或代码。参考页 https://store.steampowered.com/app/1599600/ 和 https://store.steampowered.com/app/1135690/ 。
- 用 OpenAI 图像生成辅助制作三个原创 PNG 原稿。Resources/atelier/dusk.png 是青石地面，dusk_trim.png 分为花窗、器物架与剪纸屏风三栏，counters.png 分为供料和加工两块无字底座。文字、动态物品、选中框分别由游戏绘制。沿用原有双厨和 B 的食材、加工图标。
- AI 辅助修改 level_scenes.cpp、level_editor_scene.cpp、InputProbe.cpp、kitchen_view.cpp。场景持有绘图节点，局内有效时间推进浮尘与灯光，重开重置。装饰不写入地图或存档。每帧复用一个绘图节点，粒子数量固定，屏风逐格读取真实布局。只在朝向变化时重选角色贴图区域，脚步仍由实际位移驱动。
- 复核重点为两种底色下的玩家形状、夜市隔墙缺口、双装盘台、备用炉位和编辑器选中位置。动态状态与菜单试玩仍需真实键鼠复测。

## A 角色动作与地图预览

AI 协助梳理 ChefView 和 ChefMotion 的所有权边界，修改 InputProbe、review_levels、review_level_editor，并扩充 chef_pose_test 和 editor_preview_test。算法与验证范围见 [复核记录](A_MOTION_AND_PREVIEW.md)。

## 2d5d273 之后的地图与交互视觉复核

AI 辅助修改 A 的 layout_view.cpp/.h、kitchen_view.cpp 和 InputProbe.cpp 中的地图显示部分。菜单、编辑器和游戏共用 T 格的炉位标记。地图重绘时按布局扫描通道与灯光，复杂度 O(宽 × 高)。绘制函数只借用布局，父节点管理图形。预警和受阻各建一个节点，逐帧只切换可见性与预警缩放。角色角标采用不同收边距离，保持工位文字中间区域无遮挡。未修改加工、订单、位移请求、计时或碰撞。

沿用已配置的 Mac Debug 工程，运行 cmake --build ../build-ab-review --target KitchenGame --parallel 5 和 git diff --check。重跑既有十组接口测试可执行文件，全部通过。独立测试程序向引擎派发按键事件，核对取料、预警、受阻、让位后移炉、选关预览和夜市通道截图。验收程序未包含模拟输入。双人同时指向同一工位、编辑后改道和 Windows 尚待验证。

### 光影与双厨步态

- Kenney Vleugels 的 [Particle Pack 1.1](https://kenney.nl/assets/particle-pack)，授权 [CC0](https://creativecommons.org/publicdomain/zero/1.0/)。只取 PNG (Transparent) 下的 circle_05.png 和 star_07.png，原图及许可位于 Resources/atelier/kenney/。贴图与原包逐字节核对，运行时调整位置、色调、大小和透明度。前者模拟窗光和灯笼漫反射，后者点缀备用炉位的黄铜边缘。未引入其他人物图集或食材素材。
- AI 辅助实现 chef_pose.h 的待机相位和淡入淡出、kitchen_view.cpp 的交替抬脚与环境光、layout_view.cpp 的炉位高光。ChefMotion 仍只管理单人动作时间，姿态不写入碰撞、朝向和持物状态。每个场景由光照节点持有两个精灵，重开复用，每帧更新代价固定。没有额外定时器或继承层次。
- 复核命令为 zsh ../ab-build.command 和 bash ../ab-test.sh（工作区本地脚本）。chef_pose_test.cpp 新增静止、暂停冻结、撞墙收势和重置断言。键盘实机和 Windows 构建须在新版本上另验。

### 个人终审工作区（基于 7d6e2da）

AI 协助复核 A 的控制、地图和可视化代码，发现直接传入非标准宽度草稿时可绕过坐标检查。修改 Classes/Map/review_level_editor.h，并在 tests/editor_preview_test.cpp 覆盖空行、短行、超长行、读档失败保留原稿。原版在 13 列放墙用例上复现断言失败，修复后 SANITIZE=1 bash tools/check_a.sh 十组通过，Mac Debug 重新编译成功。AI 还协助编写 tools/check_a.sh、README.md、A_FINAL_REVIEW.md 和 A_DEFENSE.md。原始对话需按课程要求另附，最终提交号及 Windows 结果待补。

P0 复核将 InputProbe.cpp 的输入监听、界面刷新、移炉反馈、移动与声音拆成文件内部函数。普通和消毒器测试各通过十组，Mac 已进入中央岛台。场景按键回归和 Windows 新构建待验。详见 [模块与对话索引](A_AI_INDEX.md)。
