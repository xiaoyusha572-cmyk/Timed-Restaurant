# A 模块复核记录 · 角色动作与出生点预览

以 e8f5870 为基线。此记录更新早期 P0 说明中的角色绘制部分。

## 为什么采用组合

InputProbe.cpp 的 SessionState 通过固定长度数组中的 unique_ptr 分别管理两名玩家的 ChefView，禁止复制视图。场景节点树持有绘图节点，视图借用节点，仅在本场景存活期间使用。body() 和 carry() 为食材显示提供挂点。两名玩家行为相同，配色和朝向不同，无需派生两个厨师类。

chef_pose.h 的 ChefMotion 不依赖引擎，只维护动作状态。实际位移推进脚步，持续顶墙只触发一次短反馈，交互成功才伸手。暂停冻结，重开清空。PortraitFor 选择两行三列中的贴图并处理侧面镜像。kitchen_view.cpp 将动作应用到画面，不能反写碰撞范围或食材归属。

## 为什么能一次判断多个落点

review_levels.h 的 Analyze 用广度优先搜索标记可通行连通区域，记录区域能接触的工位。出生点不改变通路，所以可固定另一位玩家，求出符合条件的空格。AnalyzeRoute 取烤炉两个位置下都可用的格子。移动被困玩家时允许移出原来的死角。缺失烤炉或重复备用位必须拒绝。普通工位移动会改变通路，继续逐格完整校验。

每种炉位遍历 V 个格子和 E 条邻接边，时间 O(V+E)，额外空间 O(V)。固定容量队列入队时标记，每格最多入队一次。数组无扩容失效，位集按值返回，局部队列引用不能逃逸。若增加工位编号，须同步检查位集容量。

## 本地证据与复现

在项目根目录运行

    clang++ -std=c++11 -Wall -Wextra -pedantic -IClasses tests/chef_pose_test.cpp -o /tmp/chef-check && /tmp/chef-check
    clang++ -std=c++11 -fsanitize=address,undefined -IClasses tests/editor_preview_test.cpp -o /tmp/editor-check && /tmp/editor-check

两张图、两名玩家逐格与实际移动后构建结果核对。另用种子 20261219 比较新旧算法的 1000 份草稿，144000 个候选标志一致。复核目录的两个独立程序用 clang++ -std=c++11 -O2 -IClasses 分别在基线与当前版本编译，preview-check 输出用 cmp 比较。preview-bench 在本机一次测量中，2000 次无缓存出生点预览从 587.883 毫秒降至 9.33829 毫秒，两次有效数总和均为 101000。该数据只衡量这一项预览，不代表游戏帧率。

Mac 场景注入测试观察到 P2 取排骨、重开后双方空手且计时恢复 150 秒、进入夜市。临时测试入口已移除。真实键盘、Windows 和最终分账仍需分开验收。
