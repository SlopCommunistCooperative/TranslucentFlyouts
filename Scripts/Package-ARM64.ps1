# Keep the original ARM64 packaging command available to existing callers.
$ErrorActionPreference = 'Stop'
& "$PSScriptRoot\Package.ps1" -Platform ARM64
