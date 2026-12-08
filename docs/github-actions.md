# Automatic GitHub builds

The default firmware compiler is **Microchip XC8 4.00**, PIC18Fxxxx DFP 1.8.178.
SDCC is obsolete for this project and retained only as an optional reference.

## Firmware workflow

firmware-example.yml runs on push, pull requests and manual dispatch. It downloads
and verifies XC8 and the device pack automatically using pinned URLs and SHA-256
in toolchains/compiler-lock.json. No toolchain_url input, uploaded SDK archive,
MPLAB IDE or private bridge is needed. The compressed official XC8 distribution is
extracted without an interactive installer.

The XC8 matrix builds identical source at -Os and -O2. Each artifact contains HEX,
ELF, map, resources.json and the complete build log. A comparison job downloads
the available artifacts, verifies identical source hashes, and produces
comparison.md and comparison.json plus a GitHub job summary. Occupied Flash and
allocated RAM are reported with explicit stack-accounting notes.

To compare obsolete SDCC, use Run workflow and check include_legacy_sdcc. That job
automatically downloads SDCC 4.5.0 and gputils 1.5.0 #1285 and extracts their
installers with the runner's 7-Zip. It is not part of the default firmware build.
The comparison job includes its result when enabled.

## Uploader workflow

netloader-cli.yml builds/tests/packages Windows x64, Linux x64 and Linux ARM64.
It remains independent of the firmware compilers. It has already passed on the
public repository; the revised XC8 workflow still needs its first hosted run.

## Qualification

Local XC8 builds and actual PIC tests passed. CI does not program any hardware.
Firmware from these sanitized public examples uses an example IP/reset command;
read firmware-example.md before using it on a board. Upload the updated repository
files to GitHub to install this workflow; generating them locally does not change
the remote repository.
