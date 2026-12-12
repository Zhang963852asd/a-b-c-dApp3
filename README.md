# 学科工具箱（App3）

基于 WinUI 3 + C++/WinRT 的桌面学科工具箱，面向课堂演示与日常备课。应用为未打包（unpackaged）的 Windows 桌面程序，内置学科工具、原生白板、插件系统与 WebView2 工具页。

## 功能

- **学科工具**：语文（汉字、拼音、古诗、听写）、数学（几何、函数、公式）、英语（音标、词典）、物理/化学实验、历史、政治、生物、地理等。
- **小工具**：白板、计时器、抽签、书目、相机、思维导图、图形、钢琴、图片等。
- **白板**：画笔、橡皮、撤销/重做、清空、导出 PNG，支持鼠标与触控笔。
- **插件系统**：从文件夹安装插件，支持启用/停用、删除；插件可指向本地 HTML 或 http/https 外链。
- **其他**：工具搜索、最近使用、分组折叠、默认展开分组、启动项、深色主题等设置。

## 构建

### 环境要求

- Windows 10 1809（build 17763）或更高版本
- Visual Studio 2022 或更高版本，安装“使用 C++ 的桌面开发”工作负载及 Windows App SDK C++ 模板
- Windows App SDK 2.7.0、WebView2 Runtime
- Windows SDK 10.0.26100.0（项目固定使用该版本，以避开 10.0.28000 工具链的兼容问题）

### 步骤

1. 还原 `packages.config` 中的 NuGet 包：在 Visual Studio 中打开解决方案时会自动还原；也可以对 `App3.vcxproj` 执行 NuGet 还原。
2. 打开 `App3.slnx`，选择 `x64` / `Debug`。
3. 构建。建议使用 64 位 MSBuild（32 位 MSBuild 可能因预编译头较大而报 C3859/C1076）：

   ```powershell
   & '<VS 安装目录>\MSBuild\Current\Bin\amd64\MSBuild.exe' App3.vcxproj /p:Configuration=Debug /p:Platform=x64
   ```

4. 运行 `x64\Debug\App3\App3.exe`。运行前请确认已安装 WebView2 Runtime。

## 数据与插件

- 首次运行会在 exe 同目录创建 `Data\`，设置保存在 `Data\settings.ini`。
- 插件目录为 `Data\Plugins\<文件夹>\plugin.json`。`plugin.json` 需包含 `id`、`name`、`group`，并提供 `entry`（本地 HTML，相对路径）或 `url`（http/https 外链）之一。
- 白板内容目前仅保存在内存中，退出程序后不会保留。

## 仓库说明

仓库仅保留源代码与 `Assets` 资源，不包含 `packages/`、`x64/`、`App3/`、`Generated Files/` 等构建产物或 NuGet 缓存。
