# Standalone MSVC build, explicit flags and file list; no generated VS project.
# Notes: README.md#building and PROTOCOL.md#portable-transport.
$ErrorActionPreference = 'Stop'
Push-Location $PSScriptRoot
try {
    $locator = "${env:ProgramFiles(x86)}/Microsoft Visual Studio/Installer/vswhere.exe"
    if (!(Test-Path -LiteralPath $locator)) { throw 'Visual Studio C++ Build Tools are required.' }
    $installation = & $locator -latest -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
    if (!$installation) { throw 'MSVC C++ tools were not found.' }
    $developerCommand = Join-Path $installation 'Common7/Tools/VsDevCmd.bat'
    # Capture the tool environment without printing potentially sensitive variables.
    $environmentLines = & cmd.exe /d /s /c ('"' + $developerCommand + '" -no_logo -arch=x64 -host_arch=x64 >nul && set')
    if ($LASTEXITCODE -ne 0) { throw 'MSVC environment initialization failed.' }
    foreach ($line in $environmentLines) {
        $separator = $line.IndexOf('=')
        if ($separator -gt 0) {
            [Environment]::SetEnvironmentVariable($line.Substring(0, $separator), $line.Substring($separator + 1), 'Process')
        }
    }
    New-Item -ItemType Directory -Force bin, obj | Out-Null
    & cl.exe /nologo /std:c++17 /EHsc /O2 /MT /W4 /WX /D_CRT_SECURE_NO_WARNINGS /Foobj/main.obj src/main.cpp /link ws2_32.lib /OUT:bin/sbc-netloader.exe
    if ($LASTEXITCODE -ne 0) { throw 'MSVC build failed.' }
} finally { Pop-Location }
