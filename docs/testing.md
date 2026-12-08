# Public package tests

Run netloader-cli/tests/test_uploader.py against a locally built executable for loopback protocol tests. CI builds the uploader on Windows, Linux x64 and Linux ARM64.

The firmware workflow downloads checksum-pinned XC8 4.00 and its device pack, builds the same generated C with -Os and -O2, validates HEX checksums and protected address ranges, and publishes resource reports and compiler outputs. Obsolete SDCC is an optional manual comparison. No hardware upload occurs in CI.

Both XC8 variants and legacy SDCC compiled locally. Private XC8 firmware was also tested on the SBC65EC: the 42-block baseline, ten-block user graph, online timer changes, ADC, digital output, monitoring, progress and cancellation passed. The sanitized public example has a replacement network address and reset credential and is not the hardware-tested image. Hosted XC8 Actions results require uploading this workflow update first.
