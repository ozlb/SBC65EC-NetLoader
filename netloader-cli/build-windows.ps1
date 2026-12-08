param([string]$Compiler = 'clang++')
$ErrorActionPreference = 'Stop'
Push-Location $PSScriptRoot
try {
    New-Item -ItemType Directory -Force bin | Out-Null
    & $Compiler -std=c++17 -O2 -static -Wall -Wextra -Wpedantic -Werror src/main.cpp -lws2_32 -o bin/sbc-netloader.exe
    if ($LASTEXITCODE -ne 0) { throw 'C++ build failed.' }
} finally { Pop-Location }
