# 开发环境

Windows x64，Visual Studio 2022 Desktop C++、MSVC v143、Windows SDK、Qt 5.15.2 msvc2019_64（Widgets、Network、SerialPort、Test）。可用 Qt VS Tools 打开 .ui。设置 Qt5152PathBin 为该 Qt kit 的 bin 目录。不要将本机盘符写入工程。

在 VS 开发者终端运行 msbuild T560Controller.sln /m /p:Configuration=Debug /p:Platform=x64，Release 同理。命令行运行开发版前将 Qt5152PathBin 加入 PATH。
