# Git 协作及 AI 使用记录

## 仓库状态

团队仓库：`xiaoyusha572-cmyk/card-adventure`。C 的 V0 使用独立功能分支 `feature/c-v0`，通过 Pull Request 交接，队友检查后再合并到 main。

仓库已有内容应保留；根 README、CMake、忽略规则和 CI 的后续修改需要三人协调。源码目录交接给 A、B 后，应按 `V0接口交接.md` 确认最小接口，不各写一套战斗逻辑。

以下是后续本地协作的示例；本次已存在同名分支时，不要重复创建，改为切换和拉取。

在已经克隆的仓库根目录操作：

```sh
git switch -c feature/c-v0
git add network-v0 enemy-v0 scripts docs
git add README.md CMakeLists.txt .gitignore
git diff --cached --stat
git commit -m "Add C V0 networking and fixed enemy behavior"
git push -u origin feature/c-v0
```

执行前检查暂存内容，不包含构建产物、个人配置和无关作业；由本人真实身份提交，再发起 Pull Request。不要为了展示贡献拆造历史或冒用队友身份。

## 个人贡献记录应持续更新

记录自己理解和修改了什么，例如：搭建房主／客户端、完成 Windows 构建、排查校园网连接超时、组织热点两机测试、实现固定攻击行为、编写验证及文档。AI 生成的初稿不等同于本人独立编写，需如实说明。

## AI 辅助范围

本次使用 Codex 辅助生成／修改的范围：

- `network-v0/src/` 的 TCP 原型及平台封装。
- `network-v0/tests/`、构建脚本和操作说明。
- `enemy-v0/` 的固定攻击意图、演示和测试。
- 顶层 CMake、脚本、README 和 `docs/`。

期末按课程要求保留、导出本次相关对话；本文只是模块声明，不能替代完整对话记录。

答辩前至少应能解释：TCP 为什么要分帧、部分发送如何处理、Windows Winsock 与 POSIX 的区别、为什么真实局域网还需实测、RAII 如何关闭套接字、敌人意图为什么不直接扣血、房主权威结算的含义。

## 依赖及来源

此原型没有引入第三方源码或游戏素材。代码使用 C++17 标准库和系统网络 API；测试使用 Python 标准库。构建可使用系统编译器或 CMake；这些开发工具及系统库由各自发行方提供，不随源码包重新分发。
