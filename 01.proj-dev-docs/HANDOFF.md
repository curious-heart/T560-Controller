# 会话接续

阶段 0：远端空仓库，main 已初始化。先提交开发文档，随后实现 tasks/001-initial。尚无代码或实机验证。用 git log -3 --oneline 和 git status --short --branch 核对实际进度，未提交文件也需检查。

## 可直接发送的接续提示

请在当前 01.code 工作树继续已授权的 T560 Controller 开发。先读根 AGENTS.md、01.proj-dev-docs/README.md、用户约束、HANDOFF.md 和 tasks/001-initial 全部记录。核实 Git、已有代码及测试结果，从最后完成点续做，不覆盖未提交工作。只用 Qt 5.15.2 Widgets、VS 2022 x64，支持多设备混合串口和 TCP。FramedCameraHost 只读。完成未完功能、Debug/Release 构建、模拟和回环测试、发布脚本及同级 02.dist 验证，记录实际结果并提交推送 origin。未获实机操作许可时不得操作硬件。每阶段刷新本记录，若上下文紧张则安全交接。
