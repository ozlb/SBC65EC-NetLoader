# BLN V1.0 protocol and implementation notes

## Scope and evidence

This client is limited to SBC65EC HW2.11, PIC18F6627 and BLN V1.0. It is not a generic PIC programmer. Its protocol profile was derived from two locally supplied firmware-upgrade captures and compared with the recovered 32,000-byte FRAM-test image. See the [public evidence summary](../docs/testing.md#protocol-evidence). Raw private captures are not required to read these notes or run normal tests.

The implementation is standalone C++17 in [src/main.cpp](src/main.cpp), with explicit types, RAII socket ownership, bounded synchronous transactions and no Java, MQTT or external C++ library dependency. Function comments link to these chapters. Python is used for testing, capture inspection and toolchain verification, not by the uploader executable.

## Intel HEX validation

`loadHex` parses checksummed records of types 00 (data), 01 (EOF), 02 (segment base) and 04 (linear base). It rejects unsupported records, missing EOF, records after EOF, overlapping addresses, malformed hexadecimal, incorrect record lengths/checksums and data outside `0x0800–0x17FFF`. Configuration words and internal EEPROM records are rejected, not silently discarded. Four entry bytes at `0x0800` must be present.

Validation completes before creating network sockets, prompting for a reset password or sending reset traffic. Sparse application gaps are filled with FF because the entire application is erased first. The span is rounded up to eight bytes to match the observed PIC18 programming alignment. No record formatting or source compiler identity is required beyond these checks.

## Packet layout

The fixed UDP payload is 256 bytes. Header bytes 0 and 1 are command and command-specific count. Bytes 2–4 encode a 24-bit big-endian address/field. Bytes 5 and 7 are zero in this profile. Byte 6 makes the sum of **all 256 bytes**, including unused trailing bytes, equal zero modulo 256. Program data begins at offset 8, with a maximum length of 248.

`packet` initializes unused bytes to zero. The Java sender left stale trailing bytes in its final short packet; those bytes are not firmware. A zero-padded final packet has a different checksum but carries the same declared data and a valid full-packet checksum.

## Erase and program plan

The six command-04 erase requests reproduce the captured header fields:

| Address | Count byte | Modeled extent |
| --- | --- | --- |
| `0x000800` | `0xDF` | `0x0800–0x3FFF` |
| `0x004000` | `0xFF` | `0x4000–0x7FFF` |
| `0x008000` | `0xFF` | `0x8000–0xBFFF` |
| `0x00C000` | `0xFF` | `0xC000–0xFFFF` |
| `0x010000` | `0xFF` | `0x10000–0x13FFF` |
| `0x014000` | `0xFF` | `0x14000–0x17FFF` |

The implementation models the count as 64-byte rows minus one, up to 256 rows per request. This reproduces the observed full-application erase. It is not an erase of only the image's occupied bytes.

Command 02 writes sequential chunks of up to 248 bytes, all eight-byte aligned. The 32,000-byte reference yields 129 full writes and one eight-byte write. The final command is 06 with the captured field value `0x000013`. That field is reproduced without claiming undocumented meanings for its individual bits.

The resident bootloader is retained. The program does not write external EEPROM or FRAM, change device configuration, or implement the Java GUI's EEPROM-update option. Existing application flash above the new image is erased too.

## Discovery and board identity

Discovery sends command 01, count 05, address zero to UDP port 54211. The response has five identity bytes at offsets 8–12. The captured supported tuple is `01 02 0B 01 00`, corresponding to the board that the original GUI identifies as SBC65EC HW2.11 / BLN1.0. Other tuples are refused before erase.

Discovery waits within the selected overall deadline. Without `--reset`, the operator must enter BLN using the established manual connection/power-cycle procedure. Discovery itself does not erase, program or deliberately reset the target. An unsupported application may ignore the discovery port or return ICMP port-unreachable; those are not successful discoveries.

## Portable transport

Windows uses Winsock 2 and Linux uses POSIX sockets. `Udp` owns a connected datagram socket: only the selected peer is accepted by the socket. Numeric IPv4 avoids DNS dependence and ambiguous host resolution. `Network` brackets Winsock startup/cleanup on Windows; it is empty on POSIX. The receive loop uses select with intervals at most 100 ms so cancellation and deadlines are checked regularly.

There are no background threads in the client. The UDP emulator used by tests runs in Python on loopback; it is not part of the production executable.

## Acknowledgements and retries

Non-discovery ACKs must be 256 bytes and match request bytes 0–6, with byte 7 zero. Discovery matches command/count/address/status, validates the header-plus-five-byte identity checksum and then validates the exact board tuple. Wrong-length or mismatched ACKs are ignored until the transaction deadline.

Captured ACK tails contain overwritten NIC memory. They are **not a trustworthy echo of the complete programmed payload**, so their entire datagram checksum is not treated as flash verification. Completion means writes and finish were acknowledged, not that flash was independently read back.

Each transaction has a bounded attempt count, default three total attempts, and a per-attempt timeout. Backoff is 100 ms then 200 ms at the default count. Attempts, ACKs and failures are logged. A lost write ACK retries the identical write only; the erase/program sequence is never restarted automatically. Persistent erase failure prevents later writes and finish. A missing finish ACK is an error even if the board may already have restarted.

## Application reset

`--reset` explicitly sends one UDP application command to port 54123 before discovery. The format is `username:password m=r`. It requires an application supporting that command, which is separate from resident BLN. The password comes from `SBC_NETLOADER_PASSWORD` (or a named environment variable) or an interactive hidden terminal prompt. It is not accepted as a command-line password argument or logged.

The command is plaintext, matching the existing firmware. This uploader does not add authentication or encryption to BLN. Keep packet captures and credentials private when preparing a public repository.

## Failure and recovery

SIGINT/SIGTERM set a flag. The main flow checks it before sends, during waits and between operations. After erase starts, an error may leave the application incomplete. The client closes its socket and reports failure; it does not send finish/reset or restart erase automatically. Recover through the same BLN manual-entry route used for failed GUI uploads.

An ACK is not independent firmware verification. After any actual upload, run HTTP/ADC/reset checks appropriate to the image, and verify FRAM reads if using that test build. Hardware evidence is recorded separately from loopback tests.

## Validation evidence

The C++ executable is tested as a subprocess against a Python UDP model. Tests cover correct erase/program ordering, boot-region preservation, FF gaps/alignment, invalid HEX rejection before reset, unsupported identity, lost ACKs, stale/truncated ACKs, persistent erase failure, finish failure, read-only discovery and reset credential handling. The full reference plan is also compared with both captures: all erase/finish datagrams and all declared program bytes match the captured behavior; final unused padding is intentionally normalized.

See [TEST_RESULTS.md](TEST_RESULTS.md) for what has actually run locally, on the Raspberry Pi, and in GitHub-hosted CI. Workflows cannot establish physical-board behavior on hosted runners.
