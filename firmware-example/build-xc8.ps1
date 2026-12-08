param(
    [Parameter(Mandatory=$true)][string]$CompilerDirectory,
    [Parameter(Mandatory=$true)][string]$DevicePackDirectory,
    [ValidateSet('O0','O1','O2','Os','O3')][string]$Optimization = 'Os',
    [string]$OutputDirectory = ''
)
$ErrorActionPreference = 'Stop'
$root = $PSScriptRoot
if (!$OutputDirectory) { $OutputDirectory = Join-Path $root "build-xc8-$Optimization" }
$output = [IO.Path]::GetFullPath($OutputDirectory)
$compiler = Join-Path ([IO.Path]::GetFullPath($CompilerDirectory)) 'bin/xc8-cc.exe'
$dfp = Join-Path ([IO.Path]::GetFullPath($DevicePackDirectory)) 'xc8'
if (!(Test-Path -LiteralPath $compiler) -or !(Test-Path -LiteralPath $dfp)) { throw 'Missing XC8 compiler or PIC18Fxxxx DFP.' }
New-Item -ItemType Directory -Force $output | Out-Null
$flags = @('-mcpu=18F6627', "-mdfp=$dfp", '-mcodeoffset=0x800', '-mno-config', "-$Optimization", '-std=c99')
$defines = @('-DADC_HTTP_APP','-DADC_FRAM_TEST','-DIMNODES_NATIVE')
$includes = @("-I$root", "-I$root/generated", "-I$root/src/native-runtime", "-I$root/src/adc-led-http",
    "-I$root/src/adc-led-reset", "-I$root/src/fram-test", "-I$root/src/web-image-loader", "-I$root/src/web-image-loader/uip")
# The same translation units and graph are used by the SDCC build.
$sources = @('src/adc-led-http/main.c','src/web-image-loader/uip/uip.c','src/web-image-loader/uip/uip_arp.c',
    'src/adc-led-http/http.c','src/adc-led-http/eeprom-read.c','src/adc-led-reset/bench-ethernet.c',
    'src/fram-test/fram-read.c','src/native-runtime/blocks.c','src/native-runtime/runtime.c',
    'src/native-runtime/protocol.c','src/native-runtime/udp.c','generated/generated_graph.c') |
    ForEach-Object { Join-Path $root $_ }
Push-Location $output
try {
    & $compiler --version
    & $compiler @flags @defines @includes @sources '-Wl,-Map=native-runtime.map' -o native-runtime.elf
    if ($LASTEXITCODE -ne 0) { throw 'XC8 compilation/link failed.' }
    if (!(Test-Path -LiteralPath native-runtime.hex)) { throw 'XC8 produced no application HEX.' }
    Get-Item -LiteralPath native-runtime.hex
} finally { Pop-Location }
