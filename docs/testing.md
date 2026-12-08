# Public package tests

## Protocol evidence

Run netloader-cli/tests/test_uploader.py against a locally built executable.
It uses a generated loopback UDP model; private captures and hardware logs are
not required or included. The original implementation was compared with captures
and exercised on SBC65EC hardware, but a hosted build is not a hardware test.

For the firmware example, build with the separately provisioned pinned SDK and
run firmware-example/check-build.py against its output. The sanitized example
has compiled locally and passed protected-address/map checks. No upload of that
example is performed by CI. XC8 support and hardware comparison remain future work.
