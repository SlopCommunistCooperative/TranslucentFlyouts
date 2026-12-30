[CmdletBinding()]
param(
    [ValidateSet('ARM64', 'x64', 'All')]
    [string] $Platform = 'All',
    [ValidateSet('Release', 'Debug')]
    [string] $Configuration = 'Release',
    [switch] $Rebuild,
    [switch] $SkipRestore,
    [switch] $SkipPackage
)

$ErrorActionPreference = 'Stop'
$root = Split-Path $PSScriptRoot -Parent
$solution = Join-Path $root 'TranslucentFlyouts.sln'
$vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
if (!(Test-Path -LiteralPath $vswhere)) {
    throw 'Install Visual Studio 2022 or Build Tools 2022 with the C++ build tools.'
}

function Invoke-BuildTool {
    param([string] $Tool, [string[]] $Arguments)
    & $Tool @Arguments
    if ($LASTEXITCODE -ne 0) {
        throw "$Tool failed with exit code $LASTEXITCODE."
    }
}

function Get-BuildTools([string] $Target) {
    $tools = if ($Target -eq 'ARM64') { 'ARM64' } else { 'x86.x64' }
    $install = & $vswhere -latest -products '*' -version '[17.0,18.0)' -requires Microsoft.Component.MSBuild "Microsoft.VisualStudio.Component.VC.Tools.$tools" -property installationPath
    if (!$install) {
        throw "Install the Visual Studio 2022 MSVC v143 C++ tools for $Target."
    }
    return $install
}

function Build-Arm64Detours([string] $Install, [string] $HostArch) {
    # The Detours 4.0.1 NuGet package contains only x86 and x64 libraries.
    $revision = 'adb07604aa56508448b95bf037c2a6d0d3b6831a'
    $source = Join-Path $root 'packages\Detours-arm64'
    if (!(Test-Path -LiteralPath "$source\.git")) {
        if ($SkipRestore) { throw "Missing $source. Run once without -SkipRestore." }
        if ((Test-Path -LiteralPath $source) -and (Get-ChildItem -LiteralPath $source -Force)) {
            throw "Expected a Git checkout in $source. Move the existing files aside first."
        }
        Invoke-BuildTool git @('init', '--quiet', $source)
    }
    $current = & git -C $source rev-parse --verify --quiet HEAD
    if (!$current -and !$SkipRestore) {
        Invoke-BuildTool git @('-C', $source, 'fetch', '--depth', '1', 'https://github.com/microsoft/Detours.git', $revision)
        Invoke-BuildTool git @('-C', $source, 'checkout', '--quiet', '--detach', $revision)
        $current = & git -C $source rev-parse --verify HEAD
    }
    if ($current -ne $revision) {
        throw "Expected Detours $revision in $source. Check the local checkout before retrying."
    }

    # Keep the developer environment local to NMake, even when building both platforms.
    $devCmd = Join-Path $Install 'Common7\Tools\VsDevCmd.bat'
    $force = if ($Rebuild) { '/A' } else { '' }
    Push-Location -LiteralPath "$source\src"
    try {
        $command = "call `"$devCmd`" -no_logo -arch=arm64 -host_arch=$HostArch && nmake /NOLOGO $force DETOURS_TARGET_PROCESSOR=ARM64"
        Invoke-BuildTool $env:ComSpec @('/d', '/c', $command)
    } finally {
        Pop-Location
    }
}

$hostArch = if ($env:PROCESSOR_ARCHITECTURE -eq 'ARM64' -or $env:PROCESSOR_ARCHITEW6432 -eq 'ARM64') { 'arm64' } else { 'amd64' }
$target = if ($Rebuild) { 'Rebuild' } else { 'Build' }
foreach ($arch in 'ARM64', 'x64') {
    if ($Platform -ne 'All' -and $Platform -ne $arch) { continue }
    Write-Host "[$arch] $target $Configuration"
    $install = Get-BuildTools $arch
    $msbuild = Join-Path $install "MSBuild\Current\Bin\$hostArch\MSBuild.exe"
    if ($arch -eq 'ARM64') { Build-Arm64Detours $install $hostArch }
    $options = @(
        $solution, '-nologo', '-m:1', '-nr:false', '-v:minimal', '-clp:Summary',
        "-t:$target", "-p:Configuration=$Configuration", "-p:Platform=$arch"
    )
    if (!$SkipRestore) { $options += '-restore', '-p:RestorePackagesConfig=true' }
    Invoke-BuildTool $msbuild $options
    if ($Configuration -eq 'Release' -and !$SkipPackage) {
        & "$PSScriptRoot\Package.ps1" -Platform $arch
    }
}
