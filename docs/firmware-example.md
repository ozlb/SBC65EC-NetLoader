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



## Default XC8 build

```powershell
python toolchains/setup.py --compiler xc8 --output ci-toolchains
./firmware-example/build.ps1 -ToolchainDirectory ./ci-toolchains -Optimization Os
python firmware-example/check-build.py --native-output firmware-example/build
```

XC8 4.00 and PIC18Fxxxx DFP 1.8.178 are downloaded from pinned upstream URLs and
verified. The same generated graph and support sources are used for -Os, -O2 and
optional legacy SDCC. compiler-port.h maps only device headers, watchdog/reset
intrinsics and compiler-specific storage declarations. Application entry is
0x0800, with configuration/EEPROM generation disabled and complete HEX checks.

## Obsolete SDCC reference

SDCC remains available only through build-sdcc-legacy.ps1 or the manual Actions
comparison checkbox. The pinned original snapshot is preserved in the private
workspace; automatic public setup fetches the equivalent versioned upstream tools.
No SDK binary is committed to this source package.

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



## Compiler comparison

XC8 is now the primary compiler. The workflow produces separate -Os/-O2 artifacts
and optionally obsolete SDCC artifacts from identical application sources.
Record Flash occupancy, static/compiled-stack RAM, compiler options and source
hashes. SDCC's allocation includes a separate 256-byte stack reservation; XC8
reports compiler-managed compiled-stack storage. These are not measurements of
maximum runtime stack use.

The initial identical-source three-node example used 53,320 Flash bytes with
SDCC, 19,430 with XC8 -Os and 22,640 with XC8 -O2. A separate ten-block private
hardware graph passed under XC8, as did the 42-block baseline and live parameter
checks. The public sanitized image itself is not automatically hardware-qualified
by a CI build. It has a separate example address/reset configuration.

## Source notices



uIP files retain their upstream copyright/license headers. Compiler/device

headers/startup/libraries are supplied by the separately provisioned SDK rather

than copied into this repository.

