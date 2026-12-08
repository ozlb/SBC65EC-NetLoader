# SBC65EC C++ netloader and generated firmware example

This proposed public repository contains the standalone C++ netloader-cli and one
complete, sanitized, generated-C PIC18F6627 application example. The private
blockuts bridge/exporter is not included or required to build the example.

- [Uploader](netloader-cli/README.md): Windows/Linux builds, Intel HEX validation,
  bounded UDP transactions and tests.
- [Firmware example](docs/firmware-example.md): generated graph and support source,
  default XC8 build, resource validation and optional obsolete SDCC comparison.
- [GitHub Actions](docs/github-actions.md): automatic CLI builds/tests/packages and
  automatic XC8 -Os/-O2 firmware artifacts and a comparison report.

The resident BLN1.0 bootloader is retained; application code starts at 0x0800.
Do not confuse application HEX with the bootloader itself. This package has been
prepared locally; it has not been published or run on hosted GitHub infrastructure.

XC8 4.00 is the default. Compiler/device dependencies are downloaded automatically; no manual SDK URL is required. SDCC is an optional obsolete comparison only.
