# T560 Controller 项目指令

适用于本仓库全部目录。开始任务前按顺序阅读 [文档入口](01.proj-dev-docs/README.md)、[项目上下文](01.proj-dev-docs/agent-guidance/project-context.md) 和 [用户约束](01.proj-dev-docs/agent-guidance/user-constraints.md)，再按任务阅读专项文档。

- FramedCameraHost 仅供只读参考，禁止在其中写入、构建、切换分支或操作 Git。它的授权不适用于本项目。
- 只用 Qt 5.15.2 Widgets 和 VS 2022 x64。禁止 Qt 6 和 QML。首版支持多个串口和 TCP 设备混合在线。
- 修改前检查 git status，保留已有工作。禁止提交本机连接参数、密钥、日志、编译产物或发布包。
- 每项功能或修复在 01.proj-dev-docs/tasks 下建档，需求和验证标准先行。同步更新相关设计、用户约束、缺陷原因、修复和验证结果。
- 设备操作必须绑定唯一 ID。不得在连接、重连、切换设备时隐式写入或触发。未获实机操作许可时只用模拟或回环测试。避免在日志中泄露敏感配置。
- 提交前检查差异和文档链接，构建 Debug / Release x64，执行相关测试。区分模拟、实机、未测及失败。新增文本使用 UTF-8，Windows 脚本兼容 PowerShell 5.1。
