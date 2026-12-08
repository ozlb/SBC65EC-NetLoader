# Complete generated C example

The example contains the actual direct-C graph, state/parameter variables,
monitoring accessors, portable kernels, PIC board loop, ADC/LED, Ethernet/uIP,
HTTP, application reset and read-only FRAM support. All application source needed
for the SDCC link is present. The private graph exporter/engineering bridge is
not required or distributed.

## Graph

The sanitized graph is SBC65EC I/O + TOn with negated feedback + TOf driving the
LED. source.nodes records the example design; generated/generated_graph.c and .h
are the material submitted to the compiler. The manifest contains sanitized
example identities only. Modify generated C directly for compiler experiments.

## Build

Use the preserved SDCC 4.5.0 #15242 / gputils 1.5.0 #1285 Windows snapshot, including
PIC16 target, device header/library, crt0iz startup and 18f6627 linker support.
Compiler binaries are not bundled in this source package.

```powershell
./firmware-example/build.ps1 -ToolchainDirectory C:/path/to/extracted-sdk
python firmware-example/check-build.py --fram-readonly --native-output firmware-example/build
```

The SDK directory contains tools/sdcc and tools/gputils. The build writes
native-runtime.hex, native-runtime.map and assembly into firmware-example/build;
the checker writes resources.json and rejects protected/out-of-range HEX records.
The linker reserves bootloader Flash 0x0000?0x07FF and places the application from
0x0800 through 0x17FFF. Board assumptions are HW2.11/PIC18F6627, 40 MHz and XINST
disabled. The example uses its own static 192.168.50.99 address/gateway, not the live
bench configuration. Set an appropriate address before hardware deployment.

## Runtime and storage

Graph scheduling is 10 ms in src/adc-led-http/main.c; the main loop polls networking
and ADC between scans rather than sleeping. Timer presets are integer milliseconds.
The code is a full application example, not a bytecode interpreter. General Float
Math remains outside this example.

The root HTTP page assumes an existing compatible external web image; that image
and all private EEPROM/FRAM contents are deliberately not included. Live CGI and
graph/network code are in source. No external storage is written by the uploader.
Remote reset uses the explicit CHANGE_ME placeholder in example-config.h. Configure
it for a board before using --reset, or enter BLN using the established manual
procedure. Do not copy real credentials into a public repository.

## Comparing XC8 later

Use this exact generated graph AND support source for both compilers. Record
compiler versions, optimization/license mode, startup/linker configuration,
application Flash, static RAM/reserved and measured stack, graph scan timing and
numeric/monitoring correctness. Port SDCC-specific memory qualifiers/startup only
as needed; preserve their meaning and the bootloader relocation. XC8 support is
not implemented or claimed by this package yet.

## Source notices

uIP files retain their upstream copyright/license headers. Compiler/device
headers/startup/libraries are supplied by the separately provisioned SDK rather
than copied into this repository.
