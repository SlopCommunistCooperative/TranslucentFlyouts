param(
    [Parameter(Mandatory)]
    [ValidateSet('ARM64', 'x64')]
    [string] $Platform
)

$ErrorActionPreference = 'Stop'
$root = Split-Path $PSScriptRoot -Parent
$arm = $Platform -eq 'ARM64'
$arch = if ($arm) { 'ARM64' } else { 'x64' }
$suffix = if ($arm) { 'ARM64' } else { '64' }
$machine = if ($arm) { 0xaa64 } else { 0x8664 }
$release = Join-Path $root "Build\$arch\Release"
$package = Join-Path $release 'Package'
$archive = Join-Path $root "Build\TranslucentFlyouts-$arch.zip"

# Stage only named inputs. The DLL under Release\import is a link-time stub.
$main = "TFMain$suffix.dll"
$inputs = [ordered]@{}
foreach ($name in $main, "TFModern$suffix.dll", 'Microsoft.WindowsAppRuntime.Bootstrap.dll') {
    $inputs[$name] = Join-Path $release $name
}
if (!$arm) {
    $inputs['dbghelp-for-tf.dll'] = Join-Path $root 'Tools\x64\dbghelp.dll'
    $inputs['symsrv-for-tf.dll'] = Join-Path $root 'Tools\x64\symsrv.dll'
    $inputs['symsrv.yes'] = Join-Path $root 'Tools\x64\symsrv.yes'
}
foreach ($name in $inputs.Keys) {
    if (!(Test-Path -LiteralPath $inputs[$name] -PathType Leaf)) {
        throw "Missing $($inputs[$name]). Build $arch Release before packaging."
    }
    if ($name -notlike '*.dll') { continue }
    $bytes = [IO.File]::ReadAllBytes($inputs[$name])
    $pe = [BitConverter]::ToInt32($bytes, 0x3c)
    if ([BitConverter]::ToUInt32($bytes, $pe) -ne 0x4550 -or
        [BitConverter]::ToUInt16($bytes, $pe + 4) -ne $machine) {
        throw "$name is not a $arch PE image"
    }
    if ($name -eq $main) {
        $image = [Text.Encoding]::ASCII.GetString($bytes)
        if (($arm -and ($image -match 'dbghelp-for-tf\.dll' -or $image -notmatch 'dbghelp\.dll')) -or
            (!$arm -and $image -notmatch 'dbghelp-for-tf\.dll')) {
            throw "Unexpected DbgHelp dependency in $main. Rebuild $arch Release."
        }
    }
}

New-Item -ItemType Directory -Path $package -Force | Out-Null
$files = foreach ($name in $inputs.Keys) {
    Copy-Item -LiteralPath $inputs[$name] -Destination (Join-Path $package $name) -PassThru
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
        '"Disabled"=dword:00000000'
        '"EnableThemeColorization"=dword:00000000'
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
    $command = '"%SystemRoot%\System32\rundll32.exe" "%~dp0{0}",Main /{1}' -f $main, $action
    Set-Content -LiteralPath $path -Encoding ASCII -Value @('@echo off', $command)
    $files += Get-Item -LiteralPath $path
}
Compress-Archive -LiteralPath $files.FullName -DestinationPath $archive -Force
Get-Item -LiteralPath $archive
