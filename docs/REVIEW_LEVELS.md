# 联调关卡和编辑器核心

游戏验收场景通过 KITCHEN_REVIEW_LEVEL 选择 island 或 corridors。代码中的 ReviewLevels() 提供关卡 ID、名称和布局，LoadReviewLevel() 从目录生成 KitchenMap。两图沿用工位 1 肉、2 番茄、3 生菜、6 砧板、7 炉子、9 装盘台、10 出餐点。

C 的界面可从目录构造 ReviewLevelEditor，用 SetWall 和 MoveMarker 修改草稿，用 Layout 读取显示数据。Build 返回校验后的地图。坐标以左下为原点。墙只能覆盖空地，工位和出生点只能移入空地。校验覆盖尺寸、符号、唯一出生点、工位编号和从两个出生点到各工位的相邻可达性。

Save 和 Load 接受标准流，可传入文件流或测试用字符串流。格式为 KITCHEN_LAYOUT 1 后接六行各十二列的布局。无效草稿不会写入输出流，读取失败保留当前草稿。调用方负责打开文件并处理 I/O 错误。固定尺寸、工位类型与格式版本用于当前两张联调地图。

```sh
clang++ -std=c++11 -Wall -Wextra -Werror -IClasses tests/review_levels_test.cpp -o /tmp/review-level-test
/tmp/review-level-test
```

## 双人选关与出餐

直接启动进入选关页。点击开始游戏或按 1、2 进入对应厨房。Esc 返回选关，P 暂停或继续，R 在当前地图重开。指定 KITCHEN_REVIEW_LEVEL 仍可直达 island 或 corridors。

两图共用出餐点 10。把熟肉、先切再加热的番茄，或切好的番茄和生菜放到装盘台，空手取盘后到出餐点交付。两人都能完成同一份菜的不同步骤。失败时保留餐盘，成功只结算一单。用 CMake 选项 TIMED_RESTAURANT_BUILD_FOOD_TESTS=ON 启用工位和订单测试，order_flow_contract 会在目录里的每张图分别运行三道菜的测试。

## 编辑和试玩

从关卡卡片进入“编辑地图”。选择“移动”后点一个工位或出生点，再点空地。选择“放墙”或“擦墙”后点击对应格子。编辑期间允许暂时堵住通道，保存和试玩时会检查两个出生点是否都能到达每个工位。

每张原图各有一个本机存档，放在 Cocos 可写目录下的 kitchen-island.layout 和 kitchen-corridors.layout。重新启动后从对应的编辑页点击“读取存档”，再点“试玩这张图”。试玩时按 Esc 返回草稿。“恢复初始”会调回原图，只有点“保存地图”才会更新存档。

## 连续出餐和结算

两人共用分数。烤肉、烤番茄、沙拉的基础分依次是 20、25、30。两张图都启用连单奖励。交单后 20 秒倒计时内再交一单加 5 分，从连续第三单起每单加 10 分。错菜、无匹配订单、订单超时或奖励倒计时归零会中断连单。P 暂停时连单时间一起停。

150 秒结束后查看是否达到 75 分，以及交付数、超时数、最高连单和累计奖励。R 重开当前地图，Esc 回选关或编辑页。基础分测试继续使用默认的普通计分模式，连单测试显式开启 ScoringMode::Streak。
