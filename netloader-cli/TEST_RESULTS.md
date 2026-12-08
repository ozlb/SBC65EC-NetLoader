# Uploader qualification

The C++ uploader has local subprocess tests against a generated loopback UDP
model for HEX validation, protected regions, transaction ordering, retries,
partial failures, finish behaviour and reset credential handling. Real SBC65EC
uploads were also exercised during development; private logs/captures are not
included in this public subset. Successful upload means acknowledged writes,
not independent Flash readback. Run tests/test_uploader.py and the prepared CI
before publishing a release. Hosted CI has not yet been executed for this package.
