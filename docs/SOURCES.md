# 参考来源与许可

A 后续的角色、地图和交互修改见 [A 模块开发与复核记录](A_PLAYER_MAP_LOG.md)。

## 课程与玩法参考

- 课程要求：《2026 年程序设计范式期末项目说明》，选题二“限时餐厅（参考《胡闹厨房》）”。课程文件由组员按课程渠道取得。
- 引擎学习：[Cocos2d-x 中文手册](https://docs.cocos.com/cocos2d-x/manual/zh/)。
- 玩法参考：课程列出的《胡闹厨房》及 Cooked Over；参考不代表获得其源码或素材的使用许可。

## 早期环境登记（3.17）

以下为历史记录。当前构建使用 Cocos2d-x 4.0，资源许可见[素材署名](ASSET_CREDITS.md)。

| 内容 | 来源 | 用途 | 许可与仓库状态 |
| --- | --- | --- | --- |
| Cocos2d-x 3.17 | https://github.com/cocos2d/cocos2d-x/tree/cocos2d-x-3.17 | 游戏引擎 | 引擎采用 MIT 许可，保留上游许可；引擎源码本次未上传 |
| v3-deps-142 | https://github.com/cocos2d/cocos2d-x-3rd-party-libs-bin/tree/v3-deps-142 | 引擎配套依赖 | 各组件许可分别核对、保留，不能一概按引擎许可处理；本次未上传 |
| 图片、字体、音乐与音效 | 待选择后登记具体作者及链接 | 游戏资源 | 添加前核对分发条件并记录资源路径；当前无新增游戏资源 |

正式引入第三方内容时补充：具体文件或目录、版本、作者/链接、用途、许可证位置、是否需要署名。团队原创代码与第三方源码分目录保存。

## Windows 4.0 自动构建（2026-12-05）

- 引擎与模板资源：官方 Cocos2d-x 4.0，`e3438ed3fd10a304b7ca2cd3dad9b29fead818d2`；模板图片、字体与图标由 CI 按需恢复，保留上游 licenses。
- 预编译依赖：官方 `metal-support-22`，`14040dbbcc14c12e5783c43003d9e5890c82de26`，依据 4.0 的 external/config.json 获取；保留各组件许可，不能一概按引擎 MIT 处理。
- GitHub 官方 actions/checkout、setup-python、upload-artifact 均固定到已核对的提交。
