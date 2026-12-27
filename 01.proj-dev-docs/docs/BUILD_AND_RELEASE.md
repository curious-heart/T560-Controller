# 发布

双击 deploy_release.bat 通过 vswhere 定位 VS 2022，并使用 MSBuild 构建 Release x64。也可在 PowerShell 中运行 .\package-release.ps1。参数 -SkipBuild 仅用于已有匹配二进制的场景。-OutputRoot 可指定独立验证目录。

版本从 src/main.cpp 的 setApplicationVersion 读取。每次生成带时间戳的独立目录。发布内容包含 VC143 x64 CRT、Qt DLL 和平台插件、操作说明、Git 版本及文件散列。构建完成后清除 Qt 插件路径和开发工具 PATH，运行 --smoke，成功才压缩。失败保留现场，返回非零退出码。

入口 deploy_release.bat 调用 package-release.ps1。检查 Release x64、版本和 Qt 5.15.2，使用对应 windeployqt 收集运行依赖，在同级 02.dist 生成独立版本目录、清单和 zip。不得覆盖既有版本或带入本地设置。
