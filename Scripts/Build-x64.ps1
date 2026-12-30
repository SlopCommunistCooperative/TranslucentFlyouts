# Forward build options to the shared entry point.
$ErrorActionPreference = 'Stop'
& "$PSScriptRoot\Build.ps1" -Platform x64 @args
