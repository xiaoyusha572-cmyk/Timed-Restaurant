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

- 游戏背景音乐《春のキッチン》，作曲 もっぴーさうんど，来自 OpenTracks（原 DOVA-SYNDROME）。游戏内背景播放使用了约 49 秒的剪辑循环。第三方音轨由各开发者从曲目页取得后本地准备，项目许可不覆盖音源。见[音乐准备说明](BGM.md)和[随包使用说明](../Resources/music/NOTICE.txt)。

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




