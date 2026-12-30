# TranslucentFlyouts

[Build for ARM64 and x64](#build-for-windows) · [简体中文](./ReadMe/zh-cn.md)

TranslucentFlyouts makes Win32 popup menus translucent on Windows 10 and 11. This fork of [ALTaleX531/TranslucentFlyouts](https://github.com/ALTaleX531/TranslucentFlyouts) includes ARM64 and x64 build scripts and optional WinUI menu presets.

![The Windows 11 Bloom wallpaper showing through the acrylic context menu and New submenu](./Images/Acrylic/Bloom-New.png)

[Version 1](https://github.com/ALTaleX531/TranslucentFlyoutsV1) · [GNU LGPL v3](./COPYING.LESSER)

## Catalog
- [Gallery](#gallery)
- [Build for Windows](#build-for-windows)
- [How to use](#how-to-use)
- [How to configure](#how-to-configure)
- [Limitations & Compatibility](#limitations-and-compatibility)
- [Dependencies & References](#dependencies-and-references)

## Gallery

<p align="center">
  <img src="./Images/Acrylic/Bloom-File.png" width="49%" alt="Copy as path highlighted in an acrylic file menu over the light Bloom wallpaper">
  <img src="./Images/Acrylic/Bloom-View.png" width="49%" alt="The View submenu over the dark Bloom wallpaper on Windows 11">
</p>

<details><summary><b>Acrylic</b></summary>

Windows 10   
![Windows10 Light Mode](./Images/Acrylic/LightMode_Windows10.png)
![Windows10 Dark Mode](./Images/Acrylic/DarkMode_Windows10.png)

Windows 11  
![Windows11 Light Mode](./Images/Acrylic/LightMode_Windows11.png)
![Windows11 Dark Mode](./Images/Acrylic/DarkMode_Windows11.png)
</details>

<details><summary><b>Mica/MicaAlt (Windows 11 Only)</b></summary>

> ![MicaAlt](./Images/Mica/DarkMode_Windows11(MicaAlt).png)
</details>

<details><summary><b>Custom Rendering Sample</b></summary>

![Sample 1](./Images/CustomRendering/LightMode_Sample1.png)
![Sample 2](./Images/CustomRendering/LightMode_Sample2.png)
</details>

<details><summary><b>Fluent Animations</b></summary>

![Sample 1](./Images/FluentAnimations/Sample1.gif)   

![Sample 2](./Images/FluentAnimations/Sample2.gif)   

</details>

## Build for Windows

Run one command in PowerShell from the repository root. Each script locates Visual Studio, restores the project's pinned dependencies, compiles the solution and packages an unsigned Release build. You can also invoke the script by its full path from another directory.

| Target | Command | Archive |
| --- | --- | --- |
| ARM64 | `.\Scripts\Build-ARM64.ps1` | `Build\TranslucentFlyouts-ARM64.zip` |
| x64 | `.\Scripts\Build-x64.ps1` | `Build\TranslucentFlyouts-x64.zip` |
| Both | `.\Scripts\Build.ps1 -Platform All` | Both archives, built sequentially |

### Prerequisites

- Windows PowerShell 5.1 or PowerShell 7, Visual Studio 2022 or Build Tools 2022 with MSBuild, and Windows SDK 10.0.26100.0 or later.
- MSVC v143 C++ tools for each target. Select the ARM64 tools for ARM64 and the x64/x86 tools for x64.
- Git for Windows for ARM64. The first build needs NuGet access and, for ARM64, access to Microsoft Detours on GitHub.

### Build options

```powershell
# Both Release packages (the default)
.\Scripts\Build.ps1

# Recompile one target and refresh its ZIP
.\Scripts\Build-ARM64.ps1 -Rebuild

# Use existing dependencies and produce Debug binaries only
.\Scripts\Build-x64.ps1 -Configuration Debug -SkipRestore

# Compile a Release build without packaging
.\Scripts\Build.ps1 -Platform x64 -SkipPackage

# Repackage an existing Release build without recompiling
.\Scripts\Package.ps1 -Platform x64
.\Scripts\Package-ARM64.ps1
```

The [shared build script](Scripts/Build.ps1) accepts `-Platform ARM64`, `x64` or `All`. Both single-target scripts accept the same configuration and switches. `-SkipRestore` requires an existing NuGet restore and, for ARM64, the pinned Detours checkout. ARM64 still runs NMake to check the native library. Debug builds skip packaging.

Binaries are under `Build\<platform>\<configuration>\`. Release packages are staged in the `Package` subdirectory. Intermediate files go to `Cache\`. The scripts stop on build errors and check DLL architecture and the main DLL's DbgHelp dependency before creating a ZIP.

### Test menu styles

After a Release build, run the renderer tests for a target that can run on your machine.

```powershell
.\Scripts\Test-MenuStyles.ps1 -Platform ARM64
.\Scripts\Test-MenuStyles.ps1 -Platform x64 -MeasureDesktop
```

Both targets support `-MeasureDesktop`. The default test checks all nine effects in both themes, including keyboard focus, disabled rows, owner-drawn items, repeated painting and the GDI fallback. The optional desktop pass opens temporary windows over black and white backgrounds. It measures actual glyph and background pixels in normal, hover and focus states and fails below 4.5:1. Keep the lower-left corner of the desktop unobstructed. Tests run in their own process and leave the installed service and registry untouched.

### Architecture details

- **ARM64** builds Microsoft Detours at [the pinned revision](https://github.com/microsoft/Detours/commit/adb07604aa56508448b95bf037c2a6d0d3b6831a) under `packages\Detours-arm64`. A checkout at a different revision is left untouched. Move it aside and rerun if needed. `TFMainARM64.dll` uses Windows DbgHelp and menu compatibility mode. `Menu\NoModernAppBackgroundColor` defaults to 0. x86/x64 instruction patches and cross-thread subclass attachment are unavailable.
- **x64** uses the Detours NuGet package. TFMain uses the standard MSVC runtime to avoid a VC-LTL exception-handling failure under Windows on ARM. Packaging copies the Microsoft libraries from `Tools\x64` as `dbghelp-for-tf.dll` and `symsrv-for-tf.dll` alongside `TFMain64.dll` and `symsrv.yes`. The x64 installer copies the DbgHelp helper to System32.
- The DLL in `Release\import` is a link-time stub. Never distribute it. Both ZIPs contain the experimental TFModern DLL and its bootstrap library. The installer runs TFMain. Styling modern flyouts with TFModern still requires x64 XAML signatures.

## How to use

### Install

1. Build the ZIP for your Windows architecture using the [commands above](#build-for-windows). The [upstream releases](https://github.com/ALTaleX531/TranslucentFlyouts/releases/latest) may differ from this fork.
2. Extract the entire ZIP into a permanent folder, such as `C:\Program Files\TranslucentFlyouts`. Use only one architecture at a time. Both installers use the same sign-in task.
3. Run `install.cmd` as administrator. Building and packaging alone do not install or start the program.

Features that resolve private Windows symbols may download symbol files on first use or after a Windows update.

### Uninstall

Run `uninstall.cmd` as administrator from the installation folder. If files are in use, sign out before removing the remaining files.

### Optional menu presets

Hover and keyboard focus use a translucent neutral brush from the project's Windows App SDK. The menu adjusts the background tint for text contrast. Opaque custom highlights fall back to the WinUI brush. On Windows 11 22H2 and later, menus use Modern Acrylic for legacy Blur. See the [effect settings](Config/en-us/CONFIG.md).

Import `WinUI-menu.reg` to restore the WinUI highlight and separator colors, including after enabling theme colorization. Choose `Light-menu.reg` to also brighten the light backdrop. Both presets preserve your dark backdrop setting, outline and separator width.

## How to configure
Thanks to **[@Satanarious](https://github.com/Satanarious/)**'s hard work, a perfect and easy-to-use GUI can be found [here](https://github.com/Satanarious/TransparentFlyoutsConfig)!  
[Take me to the download page!](https://github.com/Satanarious/TransparentFlyoutsConfig/releases/latest)   

Of course, you can also modify related registry settings on your own according to the [configuration docs](./Config/en-us/CONFIG.md) .

## Limitations and Compatibility

The upstream project reported that global hooks can cause crashes in some .NET applications and games with anti-cheat software.

### Here are some situations that TranslucentFlyouts will always be automatically disabled.
#### 1. Windows 2000 Style popup menu  
![Windows2000](./Images/Unsupported/Windows2000.png)

Outdated.   
Some third-party applications like `HoneyView` may cause this issue.
#### 2. Ownerdrawn popup menu
![Ownerdrawn](./Images/Unsupported/Ownerdrawn.png)

As you can see, it is a QT popup menu.  
It really looks like the default menu, isn't it?  
But it's rendering procedure is completely different from the defualt one, making TranslucentFlyout hard to modify its visual content.  
#### **3. StartAllBack**
`StartAllBack` has built-in support for translucent popup menu, and its rendering procedure priority is higher than TranslucentFlyouts.  
> [Note!]:  
> For this reason, `v2.0.0-alpha.4` and higher versions of TranslucentFlyouts will automatically disable itself when `StartAllBack` was detected, unless there is a way to fully disable `StartAllBack`' s handling procedure.  
> However, TranslucentFlyouts is still available for other applications except `Explorer`.

**It may possibly also cause this issue when StartAllBack is installed**  
![StartAllBack_MenuItemWithFlaws](./Images/StartAllBack/MenuItemWithFlaws.png)
![StartAllBack_MenuItemColoredWithFlaws](./Images/StartAllBack/MenuItemColoredWithFlaws.png)   
As you can see there is a white border around the menu item, it will always exist until you disable or uninstall StartAllBack...  
For now, there are two ways to solve this.   
1. Set the dword value `EnableCustomRendering` to non-zero for TranslucentFlyouts.   
Registry path: HKEY_CURRENT_USER\SOFTWARE\TranslucentFlyouts\Menu\EnableCustomRendering
2. Install a custom theme.

## Dependencies and References
### [Microsoft Research Detours Package](https://github.com/microsoft/Detours)  
Detours is a software package for monitoring and instrumenting API calls on Windows.  
### [VC-LTL - An elegant way to compile lighter binaries.](https://github.com/Chuyu-Team/VC-LTL5)  
VC-LTL is an open source CRT library based on the MS VCRT that reduce program binary size and say goodbye to Microsoft runtime DLLs, such as msvcr120.dll, api-ms-win-crt-time-l1-1-0.dll and other dependencies.  
### [Windows Implementation Libraries (WIL)](https://github.com/Microsoft/wil)  
The Windows Implementation Libraries (WIL) is a header-only C++ library created to make life easier for developers on Windows through readable type-safe C++ interfaces for common Windows coding patterns.  
