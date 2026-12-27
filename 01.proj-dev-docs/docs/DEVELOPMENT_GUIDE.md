# 开发环境

T560Controller.sln 包含主程序和测试程序两个项目。T560.props 在编译时运行 uic 处理 src/device_bar.ui，各项目中间目录互相隔离。其他页面使用 QWidget 动态布局，无 QML。Qt VS Tools 可选。源码格式使用 .clang-format。

从仓库根执行以下 PowerShell 命令，测试使用临时用户设置、模拟器、TCP 本机回环和 Windows 平台插件，截图写入 build/page0.png 至 page6.png。

```powershell
$env:PATH = "$env:Qt5152PathBin;$env:PATH"
$env:QT_QPA_PLATFORM = 'windows'
& .\build\Debug\T560Tests.exe
& .\build\Release\T560Tests.exe
```

Windows x64，Visual Studio 2022 Desktop C++、MSVC v143、Windows SDK、Qt 5.15.2 msvc2019_64（Widgets、Network、SerialPort、Test）。可用 Qt VS Tools 打开 .ui。设置 Qt5152PathBin 为该 Qt kit 的 bin 目录。不要将本机盘符写入工程。

在 VS 开发者终端运行 msbuild T560Controller.sln /m /p:Configuration=Debug /p:Platform=x64，Release 同理。命令行运行开发版前将 Qt5152PathBin 加入 PATH。
