# Run after building the ARM64 Release solution.
$ErrorActionPreference = 'Stop'
$root = Split-Path $PSScriptRoot -Parent
$release = Join-Path $root 'Build\ARM64\Release'
$package = Join-Path $release 'Package'
$archive = Join-Path $root 'Build\TranslucentFlyouts-ARM64.zip'

# The import project generates a link-time stub. Never ship it as DbgHelp.
$dlls = @(
    'TFMainARM64.dll'
    'TFModernARM64.dll'
    'Microsoft.WindowsAppRuntime.Bootstrap.dll'
)
foreach ($name in $dlls) {
    $bytes = [IO.File]::ReadAllBytes((Join-Path $release $name))
    $pe = [BitConverter]::ToInt32($bytes, 0x3c)
    if ([BitConverter]::ToUInt32($bytes, $pe) -ne 0x4550 -or
        [BitConverter]::ToUInt16($bytes, $pe + 4) -ne 0xaa64) {
        throw "$name is not an ARM64 PE image"
    }
    if ($name -eq 'TFMainARM64.dll') {
        $image = [Text.Encoding]::ASCII.GetString($bytes)
        if ($image -match 'dbghelp-for-tf\.dll' -or $image -notmatch 'dbghelp\.dll') {
            throw 'Rebuild TFMain for ARM64 with the Windows DbgHelp library.'
        }
    }
}

New-Item -ItemType Directory -Path $package -Force | Out-Null
$files = foreach ($name in $dlls) {
    Copy-Item -LiteralPath (Join-Path $release $name) -Destination $package -PassThru
}
foreach ($name in 'LICENSE', 'COPYING.LESSER') {
    $files += Copy-Item -LiteralPath (Join-Path $root $name) -Destination $package -PassThru
}
$style = & (Join-Path $PSScriptRoot 'Get-WinUIMenuStyle.ps1')
$preset = Join-Path $package 'WinUI-menu.reg'
$menu = 'HKEY_CURRENT_USER\Software\TranslucentFlyouts\Menu'
$settings = @(
    'Windows Registry Editor Version 5.00'
    ''
    "[$menu]"
    '"EnableCustomRendering"=dword:00000001'
    foreach ($part in 'Hot', 'Separator') {
        ''
        "[$menu\$part]"
        foreach ($theme in $style) {
            '"{0}Mode_Color"=dword:{1:x8}' -f $theme.Mode, $theme.$part
        }
        if ($part -eq 'Hot') {
            '"CornerRadius"=dword:{0:x8}' -f $style[0].Radius
        }
    }
)
Set-Content -LiteralPath $preset -Encoding Unicode -Value $settings
$files += Get-Item -LiteralPath $preset
$light = $style | Where-Object Mode -eq 'Light'
$lightPreset = Join-Path $package 'Light-menu.reg'
$lightSettings = foreach ($line in $settings) {
    $line
    if ($line -eq "[$menu]") {
        '"LightMode_GradientColor"=dword:{0:x8}' -f $light.Backdrop
    }
}
Set-Content -LiteralPath $lightPreset -Encoding Unicode -Value $lightSettings
$files += Get-Item -LiteralPath $lightPreset
foreach ($action in 'install', 'uninstall') {
    $path = Join-Path $package "$action.cmd"
    $command = '"%SystemRoot%\System32\rundll32.exe" "%~dp0TFMainARM64.dll",Main /' + $action
    Set-Content -LiteralPath $path -Encoding ASCII -Value @('@echo off', $command)
    $files += Get-Item -LiteralPath $path
}
Compress-Archive -LiteralPath $files.FullName -DestinationPath $archive -Force
Get-Item -LiteralPath $archive
