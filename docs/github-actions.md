# GitHub Actions

netloader-cli.yml builds/tests/packages the uploader on Windows x64, Linux x64 and
Linux ARM64 (cross-compiled, tested under user-mode emulation). It does not need
the private bridge or PIC compiler.

firmware-example.yml is manually dispatched with toolchain_url, the download URL
of the preserved portable Windows SDK archive. The job verifies the exact
SHA-256 in toolchains/compiler-lock.json before extraction, builds the full
example, checks the HEX/map and uploads the source/HEX/map/resources artifact.
A usable URL must be supplied when dispatching; the compiler archive itself is
not included in this repository. No hardware upload occurs in CI.

The local package and SDK example were tested; hosted workflows have not been
run yet. A future XC8 job must compile the identical example rather than a
smaller/different application.
