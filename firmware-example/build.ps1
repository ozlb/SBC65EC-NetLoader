param(
    [Parameter(Mandatory=$true)][string]$ToolchainDirectory,
    [ValidateSet('O0','O1','O2','Os','O3')][string]$Optimization = 'Os',
    [string]$OutputDirectory = ''
)
$ErrorActionPreference = 'Stop'
$compiler = Join-Path ([IO.Path]::GetFullPath($ToolchainDirectory)) 'xc8-v4.00'
$pack = Join-Path ([IO.Path]::GetFullPath($ToolchainDirectory)) 'dfp'
if (!$OutputDirectory) { $OutputDirectory = Join-Path $PSScriptRoot 'build' }
& "$PSScriptRoot/build-xc8.ps1" -CompilerDirectory $compiler -DevicePackDirectory $pack -Optimization $Optimization -OutputDirectory $OutputDirectory
