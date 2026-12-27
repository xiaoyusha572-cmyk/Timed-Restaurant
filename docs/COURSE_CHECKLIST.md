# 课程要求与验收清单

依据《2026 年程序设计范式期末项目说明》整理。正式源码基准为 [89c10ed](https://github.com/xiaoyusha572-cmyk/Timed-Restaurant/commit/89c10ed104c3cd212e90a353480f9ef822fbd98e)。以下区分源码/文档中已实现的内容、已确认的构建结果，以及尚需小组实机或课程提交核验的事项；不将存在测试源码等同于测试已经通过。

## 登记与团队协作

- [x] 已创建 GitHub 仓库并保留历史分支。
- [ ] 核实课程组队表中的三人姓名、学号、选题二及仓库地址。
- [ ] 核实三人协作邀请、各自本机克隆及个人提交记录。
- [ ] 确认教师或助教可访问当前 Private 仓库；不擅自公开。

## 基础功能与对应源码

| 课程要求 | 正式版本实现与核对入口 | 最终实机复测 |
| --- | --- | --- |
| 移动、墙体/工位碰撞、拾放、单件持物和无效操作反馈 | [玩家模块](../Classes/Player/)；[移动测试](../tests/player_motion_test.cpp)、[工位交互测试](../tests/station_actions_test.cpp) | 两人同时按键、窗口切换、争用 |
| 至少三种食材、切配、加热、装盘及取料/出餐 | [食材工位](../Classes/FoodStation/)；[工位测试](../tests/station_test.cpp) | 五种食材、各工位取放 |
| 加工状态、进度、烧焦和丢弃 | [食材工位](../Classes/FoodStation/)；[验收步骤](B_WINDOWS_REVIEW.md) | 加热进度及烧焦清理 |
| 至少三道差异菜品、组合食材与多步骤加工 | [关卡与菜谱说明](REVIEW_LEVELS.md)；[订单测试](../tests/order_test.cpp) | 五道菜逐一出餐 |
| 多订单独立倒计时、正确交付结算、错误及超时反馈 | [订单流程](../Classes/OrderFlow/)；[订单测试](../tests/order_test.cpp) | 同菜多单、错菜、超时、重复提交 |
| 两张原创地图、可演示差异 | [地图模块](../Classes/Map/)；[地图测试](../tests/review_levels_test.cpp) | 两图单双人及动态炉位 |
| 选关、暂停继续、重新开始、结果界面 | [回合与场景](../Classes/OrderFlow/)；[路线测试](../tests/route_test.cpp) | 完整对局及结算、暂停、复位 |

以上功能在正式源码与现有说明中有实现或对应测试，不代表本次已逐项重新执行测试。实机验收以最终交付包为准。

## 代码、构建与交付

- [x] Windows 正式提交的 Debug、Release 构建和运行资源检查均通过：[CI 记录](https://github.com/xiaoyusha572-cmyk/Timed-Restaurant/actions/runs/52055193527)。该次未上传运行包。
- [x] [README](../README.md) 提供环境、依赖版本、构建、启动、键位及 C++ 设计说明。
- [x] 提供自动测试入口 `bash tools/check_a.sh`，以及 CMake 的 `station_test`、`order_test`、`route_test` 目标。
- [x] 仓库保留[素材署名](ASSET_CREDITS.md)、[参考来源与许可](SOURCES.md)及[许可证](../licenses/)。
- [ ] 在最终源码及交付包上重新执行测试和实机验收，记录系统、提交号、配置及结果；检查完整包的 EXE、DLL、资源、配乐（如提供）及许可。
- [ ] 核实每位成员的源码职责、实际使用的 C++ 特性（至少三项）、设计理由及个人答辩准备。
- [ ] 按课程要求提交项目说明、PPT、源码、可执行程序及完整运行资源；使用 AI 的成员保留真实交互记录及对应模块说明。
- [ ] 核实最终提交渠道、日期、答辩安排与教师仓库查阅权限。

## 选做与加分方向

正式版本包含同屏双人、连单奖励、动态工位、蒸制与关卡编辑器，具体规则见 [README](../README.md) 和 [关卡说明](REVIEW_LEVELS.md)。是否满足加分要求、实际评分以课程组和最终演示为准。

建议实机复测按 [Windows 验收步骤](B_WINDOWS_REVIEW.md) 进行，并结合自动测试结果记录，不以历史联调记录替代最终验收。
