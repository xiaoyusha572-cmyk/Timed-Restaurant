# A 的地图接口 · 第一阶段本地交接稿
实现：Classes/Map/KitchenMap.h；可执行示例：tests/player_map_contract.cpp。
格坐标原点在左下，向右 x 增大，向上 y 增大。连续坐标转格的约定为 floor((位置−地图原点)/格宽)，不得截断负数。视口缩放与脚部碰撞盒换算在移动阶段接入。
KitchenMap::Create(width,height,tiles,spawns) 接收按行排列的格子；-1 墙，0 地面，正整数是唯一工位编号。尺寸无效、编号重复或出生点无效返回空指针；成功返回独占所有权的 std::unique_ptr<KitchenMap>，调用方先检查，再通过 -> 查询或移动。Spawn(0/1) 查询两人起点，Walkable 查询通行，StationInFront 返回相邻格的工位号或 0。
B 接收 A 传来的稳定编号。MoveStation(id,target,playerFootprint) 接收所有玩家脚部覆盖格，成功后旧格释放，新格阻挡且可查询；拒绝原因见 MoveResult。调用者在成功后刷新画面。加工计时、物品所有权和操作合法性归 B。
C 使用关卡编号选关，调用 A 提供的加载入口。建议后续接口 ListLevels、LoadLevel(id)、ValidateLayout(draft)；返回关卡描述或按格定位的校验错误。这些属于约定草案，文件解析、可达性校验、编辑、存盘和 UI 待后续阶段实现。
存储：vector<int> 逐行保存格子，坐标查询 O(1)，移动按编号查找 O(格数+角色占用格数)。返回值使用编号，调用方无需长期保存 vector 元素地址。

从仓库根目录打开 VS 开发者命令提示符，运行 `cl /EHsc /utf-8 /IClasses tests\map_review.cpp /Femap_review.exe`，再运行 `map_review.exe`，依次输入 1–5，每次回车观察地图。自动断言用例在 tests/player_map_contract.cpp，可用同样方式单独编译执行。
