# Forward build options to the shared entry point.
$ErrorActionPreference = 'Stop'
& "$PSScriptRoot\Build.ps1" -Platform ARM64 @args
