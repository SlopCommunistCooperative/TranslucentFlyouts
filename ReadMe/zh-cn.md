# TranslucentFlyouts

[构建 ARM64 和 x64 版本](#从源码构建) · [English](../README.md)

TranslucentFlyouts 让 Windows 10 和 11 上的 Win32 弹出菜单呈现半透明效果。本项目基于 [ALTaleX531/TranslucentFlyouts](https://github.com/ALTaleX531/TranslucentFlyouts)，提供 ARM64 和 x64 构建脚本及可选的 WinUI 菜单预设。

![Windows 11 默认 Bloom 壁纸透过亚克力右键菜单和“新建”子菜单](../Images/Acrylic/Bloom-New.png)

[旧版 V1](https://github.com/ALTaleX531/TranslucentFlyoutsV1) · [GNU LGPL v3 许可证](../COPYING.LESSER)

## 目录

- [图库](#图库)
- [从源码构建](#从源码构建)
- [如何使用](#how-to-use)
- [如何配置](#how-to-configure)
- [一些限制和兼容性相关的问题](#limitations-and-compatibility)
- [依靠和引用](#dependencies-and-references)

## 图库

<p align="center">
  <img src="../Images/Acrylic/Bloom-File.png" width="49%" alt="浅色 Bloom 壁纸上的文件右键菜单，高亮“复制为路径”">
  <img src="../Images/Acrylic/Bloom-View.png" width="49%" alt="深色 Bloom 壁纸上的 Windows 11 亚克力菜单和“查看”子菜单">
</p>

<details><summary><b>Acrylic 亚克力模糊</b></summary>

Windows 10   
![Windows10 亮模式](../Images/Acrylic/LightMode_Windows10.png)
![Windows10 暗模式](../Images/Acrylic/DarkMode_Windows10.png)

Windows 11  
![Windows11 亮模式](../Images/Acrylic/LightMode_Windows11.png)
![Windows11 暗模式](../Images/Acrylic/DarkMode_Windows11.png)
</details>

<details><summary><b>Mica/MicaAlt 云母 (仅Windows 11)</b></summary>

![Mica](../Images/Mica/DarkMode_Windows11.png)
![MicaAlt](../Images/Mica/DarkMode_Windows11(MicaAlt).png)
</details>

<details><summary><b>自定义渲染的例子</b></summary>

![Sample 1](../Images/CustomRendering/LightMode_Sample1.png)
![Sample 2](../Images/CustomRendering/LightMode_Sample2.png)
</details>

<details><summary><b>流利的动画</b></summary>

![Sample 1](../Images/FluentAnimations/Sample1.gif)   

![Sample 2](../Images/FluentAnimations/Sample2.gif)   

</details>

## 从源码构建

在仓库根目录打开 PowerShell，按目标架构选择一条命令。脚本会自动查找 Visual Studio、还原项目指定版本的依赖、编译解决方案并生成未签名的 Release 压缩包。也可以在其他目录通过完整路径调用脚本。

| 目标架构 | 编译命令 | 输出文件 |
| --- | --- | --- |
| ARM64 | `.\Scripts\Build-ARM64.ps1` | `Build\TranslucentFlyouts-ARM64.zip` |
| x64 | `.\Scripts\Build-x64.ps1` | `Build\TranslucentFlyouts-x64.zip` |
| 两种架构 | `.\Scripts\Build.ps1 -Platform All` | 依次生成上述两个压缩包 |

### 环境准备

- Windows PowerShell 5.1 或 PowerShell 7，安装带有 MSBuild 的 Visual Studio 2022 或 Build Tools 2022，以及 Windows SDK 10.0.26100.0 或更高版本。
- 在 Visual Studio Installer 中按目标架构安装 MSVC v143 C++ 工具。ARM64 需要 ARM64 工具，x64 需要 x64/x86 工具。
- 构建 ARM64 还需要 Git for Windows。首次构建需要访问 NuGet，ARM64 还会从 GitHub 获取 Microsoft Detours。

### 常用命令

```powershell
# 默认依次构建两个架构的 Release 安装包
.\Scripts\Build.ps1

# 重新编译 ARM64 并更新压缩包
.\Scripts\Build-ARM64.ps1 -Rebuild

# 使用已还原的依赖编译 x64 Debug 版本
.\Scripts\Build-x64.ps1 -Configuration Debug -SkipRestore

# 只编译 x64 Release，跳过打包
.\Scripts\Build.ps1 -Platform x64 -SkipPackage

# 使用已有 Release 文件重新打包
.\Scripts\Package.ps1 -Platform x64
.\Scripts\Package-ARM64.ps1
```

[统一构建脚本](../Scripts/Build.ps1) 的 `-Platform` 参数可选 `ARM64`、`x64` 或 `All`。两个单架构入口支持相同的编译配置和开关。使用 `-SkipRestore` 前需要完成一次依赖还原。ARM64 还需保留指定版本的 Detours 源码，脚本仍会调用 NMake 检查本地库是否需要更新。Debug 构建默认只编译，不打包。

编译产物位于 `Build\<架构>\<配置>\`，Release 打包文件暂存于其下的 `Package` 目录，中间文件位于 `Cache\`。编译失败时脚本会停止。打包前会检查 DLL 架构和主 DLL 的 DbgHelp 依赖。

### 测试菜单样式

完成 Release 构建后，选择本机能运行的架构。

```powershell
.\Scripts\Test-MenuStyles.ps1 -Platform ARM64
.\Scripts\Test-MenuStyles.ps1 -Platform x64 -MeasureDesktop
```

两个架构都支持 `-MeasureDesktop`。默认离屏检查 9 种效果的深浅主题，覆盖键盘焦点、禁用项、应用自绘、重复绘制和 GDI 回退。加上该开关后，测试程序会在桌面左下角短暂显示黑白底图和测试菜单，采样普通、悬停及键盘选中状态下的实际字形和底色。文字对比度低于 4.5:1 时测试失败。请保持测试窗口无遮挡。测试在独立进程中运行，保留现有服务和注册表配置。

### 架构差异

- **ARM64** 在 `packages\Detours-arm64` 下编译[指定版本的 Microsoft Detours](https://github.com/microsoft/Detours/commit/adb07604aa56508448b95bf037c2a6d0d3b6831a)。如果该目录已有其他版本，脚本会保留原文件并停止。移走旧目录后可重新运行。`TFMainARM64.dll` 使用系统 DbgHelp 和菜单兼容模式，`Menu\NoModernAppBackgroundColor` 默认为 0。该版本不支持 x86/x64 指令补丁和跨线程窗口子类化。
- **x64** 使用 NuGet 提供的 Detours。TFMain 选用标准 MSVC 运行库，避免 VC-LTL 在 Windows on ARM 下处理 x64 异常时崩溃。`TFMain64.dll` 所需的微软调试库来自 `Tools\x64`，打包时会分别重命名为 `dbghelp-for-tf.dll` 和 `symsrv-for-tf.dll`，并包含 `symsrv.yes`。x64 安装程序会将 DbgHelp 辅助库复制到 System32。
- `Release\import` 下的 DLL 仅供链接，请勿分发。两个压缩包都包含实验性的 TFModern DLL 和引导库。安装脚本启动 TFMain。TFModern 仍依赖 x64 XAML 特征来处理现代浮出控件。

## How to use

如何使用

### 安装

1. 按照[构建说明](#从源码构建)生成与 Windows 架构匹配的 ZIP。[上游发行版](https://github.com/ALTaleX531/TranslucentFlyouts/releases/latest)可能与本分支不同。
2. 将完整压缩包解压到固定目录，例如 `C:\Program Files\TranslucentFlyouts`。两个架构共用同一个登录任务，请只安装其中一个。
3. 右键单击 `install.cmd`，选择“以管理员身份运行”。编译和打包不会自动安装或启动程序。

依赖 Windows 私有符号的功能在首次使用或系统更新后可能需要下载符号文件。

### 卸载

在安装目录中以管理员身份运行 `uninstall.cmd`。如果仍有文件被占用，先注销再删除剩余文件。

### 可选菜单预设

鼠标悬停和键盘选中默认共用 Windows App SDK 中的 WinUI 中性半透明高亮。菜单会根据文字对比度调整底色。自定义高亮接近不透明时，会回退到 WinUI 笔刷。Windows 11 22H2 及以上系统使用现代亚克力替代旧版模糊，详见[效果设置](../Config/zh-cn/CONFIG.md)。

导入 `WinUI-menu.reg` 可恢复 WinUI 高亮和分隔线颜色，并关闭这两项的主题着色。`Light-menu.reg` 还会提亮浅色背景。两个预设都保留原有的深色背景设置、外框和分隔线宽度。

## How to configure
如何配置   

感谢外国友人 **[@Satanarious](https://github.com/Satanarious/)** 的付出，你可以在[这里](https://github.com/Satanarious/TransparentFlyoutsConfig)找到这一个既完美又易于使用的GUI（只是目前还不支持中文）。   
[下载地址](https://github.com/Satanarious/TransparentFlyoutsConfig/releases/latest)     

当然你也可以根据[配置信息文档](../Config/zh-cn/CONFIG.md)进行手动修改相应的注册表配置

## Limitations and Compatibility

上游项目曾报告，全局钩子可能导致部分 .NET 应用和使用反作弊软件的游戏崩溃。

### 在以下的情况下，TranslucentFlyouts不可用

#### 1. Windows 2000 风格的弹出菜单  
![Windows2000](../Images/Unsupported/Windows2000.png)

老古董。  
有些第三方程序比如`HoneyView`可能会造成这样的菜单。

#### 2. Ownerdrawn popup menu
>
> ![Ownerdrawn](../Images/Unsupported/Ownerdrawn.png)

如你所见，这是一个QT弹出菜单  
是不是看着挺像系统的那种默认菜单？  
但是它的渲染流程与默认菜单截然不同，使得TranslucentFlyouts很难正确修改它的视觉内容
#### **3. StartAllBack**
`StartAllBack`具有对半透明弹出菜单的内置支持，并且它的渲染流程的优先级高于TranslucentFlyouts。  
> 注意:  
> 出于这个原因的考量，`v2.0.0-alpha.4`和更高版本的TranslucentFlyouts检测到`StartAllBack`会自动禁用自身，且该现状将继续保持直到有办法能完全禁用`StartAllBack`对弹出菜单的处理。  
> 然而，TranslucentFlyouts仍然能对其它应用程序生效除了`资源管理器`.

**它还可能导致以下的问题**  
![StartAllBack_MenuItemWithFlaws](../Images/StartAllBack/MenuItemWithFlaws.png)
![StartAllBack_MenuItemColoredWithFlaws](../Images/StartAllBack/MenuItemColoredWithFlaws.png)   
如你所见有个白白的边框环绕着高亮的菜单项，它会一直存在直到你禁用或卸载StartAllBack... 
对于现在而言，有两种办法可以解决   
1. 将dword值`EnableCustomRendering`设置为非0值。   
注册表路径: HKEY_CURRENT_USER\SOFTWARE\TranslucentFlyouts\Menu\EnableCustomRendering
2. 安装个自定义美化主题


## Dependencies and References

### [Microsoft Research Detours Package](https://github.com/microsoft/Detours)  

Detours is a software package for monitoring and instrumenting API calls on Windows.  

### [VC-LTL - An elegant way to compile lighter binaries.](https://github.com/Chuyu-Team/VC-LTL5)  

VC-LTL is an open source CRT library based on the MS VCRT that reduce program binary size and say goodbye to Microsoft runtime DLLs, such as msvcr120.dll, api-ms-win-crt-time-l1-1-0.dll and other dependencies.  

### [Windows Implementation Libraries (WIL)](https://github.com/Microsoft/wil)  

The Windows Implementation Libraries (WIL) is a header-only C++ library created to make life easier for developers on Windows through readable type-safe C++ interfaces for common Windows coding patterns.  
