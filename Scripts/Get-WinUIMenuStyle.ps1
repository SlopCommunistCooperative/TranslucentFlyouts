# Read the menu brushes from the same Windows App SDK used to build TFModern.
param([string] $HeaderPath)
$ErrorActionPreference = 'Stop'
$root = Split-Path $PSScriptRoot -Parent
$packages = [xml](Get-Content -LiteralPath (Join-Path $root 'TFModern\packages.config') -Raw)
$sdk = $packages.packages.package | Where-Object id -eq 'Microsoft.WindowsAppSDK'
$path = Join-Path $root "packages\$($sdk.id).$($sdk.version)\lib\uap10.0\Microsoft.UI\Themes\generic.xaml"
$xaml = [xml](Get-Content -LiteralPath $path -Raw)
$themes = $xaml.DocumentElement.'ResourceDictionary.ThemeDictionaries'.ResourceDictionary

function Get-MenuBrushColor($resources, $name) {
    $brush = $resources[$resources[$name].ResourceKey]
    if ($brush.Color -notmatch '^\{(?:Static|Theme)Resource (\w+)\}$') {
        throw "Cannot resolve WinUI brush $name"
    }
    $color = $resources[$Matches[1]].InnerText
    if ($color -notmatch '^#[0-9a-fA-F]{8}$' -or $color -match '^#(?:00|FF)') {
        throw "Expected a translucent WinUI color for $name, found '$color'"
    }
    return [Convert]::ToInt32($color.Substring(1), 16)
}

function Get-LightMenuBackdrop($resources) {
    # Combine WinUI's light control fill and its overlay on acrylic. Windows
    # takes a single ARGB tint for the whole popup, including the blurred area.
    $transmission = 1.0
    foreach ($key in 'ControlFillColorDefault', 'LayerOnAcrylicFillColorDefault') {
        if ($resources[$key].InnerText -notmatch '^#([0-9a-f]{2})[0-9a-f]{6}$') {
            throw "Cannot read WinUI opacity for $key"
        }
        $transmission *= 1.0 - [Convert]::ToInt32($Matches[1], 16) / 255.0
    }
    $alpha = [int][Math]::Round(255 * (1 - $transmission))
    $surface = $resources['AcrylicInAppFillColorDefaultBrush'].FallbackColor
    if ($alpha -le 0 -or $alpha -ge 255 -or $surface -notmatch '^#[0-9a-f]{6}$') {
        throw 'Expected a translucent light acrylic surface.'
    }
    return [Convert]::ToInt32(('{0:x2}' -f $alpha) + $surface.Substring(1), 16)
}

$styles = foreach ($mode in 'Light', 'Default') {
    $dictionary = $themes | Where-Object Key -eq $mode
    $resources = @{}
    foreach ($entry in $dictionary.ChildNodes) {
        if ($entry.Key) { $resources[$entry.Key] = $entry }
    }
    $radius = @($resources['ControlCornerRadius'].InnerText.Split(',') | Sort-Object -Unique)
    if ($radius.Count -ne 1) { throw 'Menu corners require a uniform radius.' }
    [pscustomobject]@{
        Mode = if ($mode -eq 'Default') { 'Dark' } else { $mode }
        Hot = Get-MenuBrushColor $resources 'MenuFlyoutItemBackgroundPointerOver'
        Separator = Get-MenuBrushColor $resources 'MenuFlyoutSeparatorBackground'
        Radius = [int]$radius[0]
        Surface = [Convert]::ToUInt32($resources['AcrylicInAppFillColorDefaultBrush'].FallbackColor.Substring(1), 16)
        Backdrop = if ($mode -eq 'Light') { Get-LightMenuBackdrop $resources }
    }
}

if (!$HeaderPath) { return $styles }

# Use the same neutral brushes for the DLL's fallback and the optional presets.
$header = @(
    '#pragma once'
    'namespace TranslucentFlyouts::MenuAppearance'
    '{'
    foreach ($style in $styles) {
        $name = $style.Mode.ToLowerInvariant() + 'Mode'
        foreach ($key in 'Hot', 'Separator', 'Surface') {
            '    constexpr DWORD {0}_{1}Color = 0x{2:X8};' -f $name, $key, $style.$key
        }
        '    constexpr DWORD {0}_HotRadius = {1};' -f $name, $style.Radius
        if ($style.Mode -eq 'Light') {
            '    constexpr DWORD lightMode_BrightBackdrop = 0x{0:X8};' -f $style.Backdrop
        }
    }
    '}'
)
Set-Content -LiteralPath $HeaderPath -Value $header -Encoding Ascii
