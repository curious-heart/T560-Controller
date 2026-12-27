# 发布

入口 deploy_release.bat 调用 package-release.ps1。检查 Release x64、版本和 Qt 5.15.2，使用对应 windeployqt 收集运行依赖，在同级 02.dist 生成独立版本目录、清单和 zip。不得覆盖既有版本或带入本地设置。
