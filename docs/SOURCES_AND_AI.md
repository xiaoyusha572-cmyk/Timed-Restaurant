# 来源、许可与 AI 辅助记录

A 后续的角色、地图和交互修改见 [A 模块开发与复核记录](A_PLAYER_MAP_LOG.md)。
B 的食材、工位和 Windows 集成工作见 [B 模块 AI 辅助摘要](B_AI_SUMMARY.md) 和 [Windows 验收](B_WINDOWS_REVIEW.md)。

## 课程与玩法参考

- 课程要求：《2026 年程序设计范式期末项目说明》，选题二“限时餐厅（参考《胡闹厨房》）”。课程文件由组员按课程渠道取得。
- 引擎学习：[Cocos2d-x 中文手册](https://docs.cocos.com/cocos2d-x/manual/zh/)。
- 玩法参考：课程列出的《胡闹厨房》及 Cooked Over；参考不代表获得其源码或素材的使用许可。

## 第三方内容登记

| 内容 | 来源 | 用途 | 许可与仓库状态 |
| --- | --- | --- | --- |
| Cocos2d-x 4.0 | [官方引擎与模板](https://github.com/cocos2d/cocos2d-x/tree/cocos2d-x-4.0) | 正式游戏引擎和模板字体、图标 | 构建时按需取得，保留上游许可证及 [项目中的引擎许可副本](../licenses/LICENSE_cocos2d-x.txt) |
| metal-support-22 | [官方预编译依赖](https://github.com/cocos2d/cocos2d-x-3rd-party-libs-bin/tree/metal-support-22) | 当前 4.0 构建依赖 | 版本和提交见下文，依赖各组件许可分别保留 |
| 《春のキッチン》 | もっぴーさうんど，[OpenTracks 曲目页（原 DOVA-SYNDROME）](https://opentracks.com/bgm/detail/2881) | 循环背景音乐 | [游戏使用条款](https://opentracks.com/help/articles/game_trpg/)；[制备说明](BGM.md)和[署名](../Resources/music/NOTICE.txt)随源码保留，音轨在本机制备 |
| 订单、菜单、脚步及工位音效 | [相关素材登记](../Resources/OrderCues/CREDITS.txt) | 交互反馈 | Kenney 界面音效和外部脚步采样的出处、CC0 信息见登记，沿用和合成音效也分别注明 |

3.17 与 v3-deps-142 是早期探索环境，当前交付使用 4.0。B 的食材和成品图集位于 `Resources/food_art/`，用于供料点、持物、编辑器和订单卡片。新增第三方素材时登记具体文件、作者、来源、用途和许可位置。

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




