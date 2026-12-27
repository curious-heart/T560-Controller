# T560 Controller

面向 Highland T560 的多设备 Windows 桌面控制软件。采用 Qt 5.15.2 Widgets、C++17 和 Visual Studio 2022 x64。每台设备可独立使用 RS-232、TCP 或模拟连接。

- [开发文档与进度](01.proj-dev-docs/README.md)
- [环境与构建](01.proj-dev-docs/docs/DEVELOPMENT_GUIDE.md)
- [制作发布包](01.proj-dev-docs/docs/BUILD_AND_RELEASE.md)
- [验证与限制](01.proj-dev-docs/tasks/001-initial/RESULT.md)

上位机显示的波形为配置预览。通信断开不能保证硬件停止输出，多台设备的命令发送时间也不能保证同步。
