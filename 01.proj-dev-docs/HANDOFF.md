# 会话接续

阶段 3：首版 1.0.0 已交付。5d6969c 为文档基线，d03781f 为主体，022bd7c 和 296d5ec 为部署修正。发布包来自干净的 296d5ec，位于同级 02.dist/T560Controller-v1.0.0-x64-20261227-103307.zip。两种配置重建、模拟和回环回归、33 项文件校验、打包和解压后隔离启动通过。详见 tasks/001-initial/RESULT.md。尚未进行实机验证。没有待恢复的代码改动或仍在运行的任务。

## 可直接发送的接续提示

在 01.code 工作树接续 T560 Controller 项目。先读 AGENTS.md、01.proj-dev-docs/README.md、用户约束、HANDOFF.md 和最近任务 RESULT.md。用 git status --short --branch、git log -5 --oneline 核对状态，保留本地修改。首版已交付，请按用户最新任务继续，避免重复已完成工作。Qt 5.15.2 Widgets、VS 2022 x64，混合串口和 TCP 多设备，FramedCameraHost 严格只读。每次变更同步更新约束、设计、测试与缺陷记录，检查 Debug/Release x64、Windows Qt 自动测试和相关发布流程，按任务提交推送 origin。未获实机操作许可时只用模拟和回环。每阶段刷新本记录，若上下文紧张则保存未提交进度与明确下一步，并停止旧会话写入后再交接。
