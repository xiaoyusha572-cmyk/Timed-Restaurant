# 联调关卡和编辑器核心

游戏验收场景通过 KITCHEN_REVIEW_LEVEL 选择 island 或 corridors。代码中的 ReviewLevels() 提供关卡 ID、名称和布局，LoadReviewLevel() 从目录生成 KitchenMap。两图沿用工位 1 肉、2 番茄、3 生菜、6 砧板、7 炉子、9 装盘台、10 出餐点。

C 的界面可从目录构造 ReviewLevelEditor，用 SetWall 和 MoveMarker 修改草稿，用 Layout 读取显示数据。Build 返回校验后的地图。坐标以左下为原点。墙只能覆盖空地，工位和出生点只能移入空地。校验覆盖尺寸、符号、唯一出生点、工位编号和从两个出生点到各工位的相邻可达性。

Save 和 Load 接受标准流，可传入文件流或测试用字符串流。格式为 KITCHEN_LAYOUT 1 后接六行各十二列的布局。无效草稿不会写入输出流，读取失败保留当前草稿。调用方负责打开文件并处理 I/O 错误。固定尺寸、工位类型与格式版本用于当前两张联调地图。

```sh
clang++ -std=c++11 -Wall -Wextra -Werror -IClasses tests/review_levels_test.cpp -o /tmp/review-level-test
/tmp/review-level-test
```
