[CmdletBinding()]
param(
    [ValidateSet('ARM64', 'x64')]
    [string] $Platform = $(if ($env:PROCESSOR_ARCHITECTURE -eq 'ARM64') { 'ARM64' } else { 'x64' }),
    [switch] $MeasureDesktop
)

$ErrorActionPreference = 'Stop'
$root = Split-Path $PSScriptRoot -Parent
$out = Join-Path $root "Cache\MenuStyles\$Platform"
$vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
$hostArch = if ($env:PROCESSOR_ARCHITECTURE -eq 'ARM64') { 'arm64' } else { 'amd64' }
$install = & $vswhere -latest -products '*' -version '[17.0,18.0)' -requires Microsoft.Component.MSBuild -property installationPath
$msbuild = Join-Path $install "MSBuild\Current\Bin\$hostArch\MSBuild.exe"
$options = @(
    (Join-Path $root 'TFMain\TFMain.vcxproj'), '-nologo', '-nr:false', '-m:1', '-v:minimal', '-clp:ErrorsOnly',
    "-p:Platform=$Platform", '-p:Configuration=Release', '-p:ConfigurationType=Application',
    "-p:SolutionDir=$root\", "-p:OutDir=$out\", "-p:IntDir=$out\obj\",
    "-p:ForceImportBeforeCppTargets=$root\Tests\MenuStyles.targets", '-p:TargetName=MenuStyles'
)
& $msbuild @options
if ($LASTEXITCODE) { throw 'Build the Release solution first, then rerun the menu tests.' }
if ($Platform -eq 'x64') {
    Copy-Item -LiteralPath "$root\Tools\x64\dbghelp.dll" -Destination "$out\dbghelp-for-tf.dll" -Force
}
$arguments = @()
if ($MeasureDesktop) { $arguments += '--desktop' }
& "$out\MenuStyles.exe" @arguments
if ($LASTEXITCODE) { throw "Menu renderer tests failed ($LASTEXITCODE)." }
