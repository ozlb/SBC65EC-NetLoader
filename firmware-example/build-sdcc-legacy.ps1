param(
    [Parameter(Mandatory=$true)][string]$ToolchainDirectory,
    [string]$OutputDirectory = ''
)
$ErrorActionPreference = 'Stop'
$root = $PSScriptRoot
if (!$OutputDirectory) { $OutputDirectory = Join-Path $root 'build' }
$sdk = [IO.Path]::GetFullPath($ToolchainDirectory)
$output = [IO.Path]::GetFullPath($OutputDirectory)
$sdcc = Join-Path $sdk 'tools/sdcc/bin/sdcc.exe'
$gputils = Join-Path $sdk 'tools/gputils'
$startup = Join-Path $sdk 'tools/sdcc/lib/src/pic16/startup/crt0iz.c'
$linker = Join-Path $gputils 'lkr/18f6627_g.lkr'
foreach ($required in @($sdcc,$startup,$linker)) {
    if (!(Test-Path -LiteralPath $required)) { throw "Missing pinned SDK input: $required" }
}
New-Item -ItemType Directory -Force $output | Out-Null
$oldPath = $env:PATH
$env:PATH = (Join-Path $gputils 'bin') + ';' + (Join-Path $sdk 'tools/sdcc/bin') + ';' + $oldPath
Push-Location $output
try {
    $script = Get-Content -LiteralPath $linker -Raw
    $range = 'START=0x0               END=0x17FFF'
    if (!$script.Contains($range)) { throw 'Unexpected linker script layout.' }
    $script.Replace($range,'START=0x800             END=0x17FFF') | Set-Content -LiteralPath app.lkr -Encoding ascii
    $flags = @('-mpic16','-p18f6627','--use-non-free')
    $defines = @('-DADC_HTTP_APP','-DADC_FRAM_TEST','-DIMNODES_NATIVE')
    $includes = @("-I$root", "-I$root/generated", "-I$root/src/native-runtime", "-I$root/src/adc-led-http",
        "-I$root/src/adc-led-reset", "-I$root/src/fram-test", "-I$root/src/web-image-loader", "-I$root/src/web-image-loader/uip")
    & $sdcc @flags '--ivt-loc=0x800' -c -o startup.o $startup
    if ($LASTEXITCODE -ne 0) { throw 'Startup compilation failed.' }
    $units = @(
        @('smoke','src/adc-led-http/main.c'), @('uip','src/web-image-loader/uip/uip.c'),
        @('uip_arp','src/web-image-loader/uip/uip_arp.c'), @('http','src/adc-led-http/http.c'),
        @('eeprom-read','src/adc-led-http/eeprom-read.c'), @('bench-ethernet','src/adc-led-reset/bench-ethernet.c'),
        @('fram-read','src/fram-test/fram-read.c'), @('native-blocks','src/native-runtime/blocks.c'),
        @('native-runtime','src/native-runtime/runtime.c'), @('native-protocol','src/native-runtime/protocol.c'),
        @('native-udp','src/native-runtime/udp.c'), @('generated-graph','generated/generated_graph.c')
    )
    $objects = @('startup.o')
    foreach ($unit in $units) {
        $object = $unit[0] + '.o'
        & $sdcc @flags '--ivt-loc=0x800' @defines @includes -c -o $object (Join-Path $root $unit[1])
        if ($LASTEXITCODE -ne 0) { throw "Compilation failed: $($unit[1])" }
        $objects += $object
    }
    & $sdcc @flags --no-crt '-Wl,-s,app.lkr' -o native-runtime.hex @objects '-Wl,-S,2,-m' '-llibc18f.lib'
    if ($LASTEXITCODE -ne 0) { throw 'Firmware link failed.' }
    Get-Item -LiteralPath native-runtime.hex
} finally {
    Pop-Location
    $env:PATH = $oldPath
}
