# SBC65EC C++ command-line uploader

Windows and Linux replacement for the Java Netloader **PC application**, accepting the existing Intel HEX files. The board keeps BLN V1.0. Supported profile: SBC65EC HW2.11 / PIC18F6627. No Java installation or Python runtime is needed to run the executable.

See [protocol and source notes](PROTOCOL.md), [test results](TEST_RESULTS.md), and [CI/publishing notes](../docs/github-actions.md).

## Building

Linux/Raspberry Pi, from this directory:

```sh
make
python3 tests/test_uploader.py --binary ./bin/sbc-netloader
```

Windows with Visual Studio C++ Build Tools:

```powershell
.\build-msvc.ps1
```

Windows with LLVM-MinGW:

```powershell
.\build-windows.ps1 -Compiler clang++
```

For that command, `clang++` must be the LLVM-MinGW compiler in PATH. Both Windows builds use a static C++ runtime. The Makefile builds natively on Linux; CI also prepares statically linked Linux packages. An x64 executable does not run on the Pi: use its matching ARM64 package or build natively. The existing tested Pi uses 64-bit Linux.

## Command-line interface

Validate the file and inspect the complete erase/program plan **without network traffic**:

```sh
sbc-netloader plan firmware.hex
```

Optionally write the outgoing erase/program/finish datagrams to a new file for offline inspection:

```sh
sbc-netloader plan firmware.hex --packets plan.bin
```

Discover BLN without erase/program:

```sh
sbc-netloader probe --host 192.168.0.99
```

Enter BLN manually while discovery is waiting, or use `--reset` with a compatible running application. That option sends one application reset request and prompts for the password without echo unless the named environment variable is set.

Explicitly erase the application and upload:

```sh
sbc-netloader flash firmware.hex --host 192.168.0.99 --reset
```

On Windows, invoke `bin\sbc-netloader.exe`; on Linux use `./bin/sbc-netloader` when not installed in PATH. The reset username defaults to `admin`; the password is not embedded in the binary. Supply `--user` and `--password-env` when required. For unattended operation, provision the environment variable through the calling environment's secret mechanism.

`flash` erases the entire application region `0x0800–0x17FFF`, even for a smaller image. HEX records touching the bootloader, configuration or internal EEPROM are rejected. External web EEPROM and FRAM are not written. Defaults are port 54211, reset port 54123, 1,500 ms per transaction attempt, three total attempts and 20 seconds for discovery. Override with `--port`, `--reset-port`, `--timeout-ms`, `--attempts` and `--wait-seconds`.

The client logs attempts, ACKs and failures and returns exit code 1 on error. Retry scheduling is local to the current transaction. Finish is sent only after every erase and programming operation was acknowledged. It does not claim independent flash readback. See [failure and recovery](PROTOCOL.md#failure-and-recovery).

## Development and notes

The code follows the standalone C++17/Makefile/RAII approach used in `rpi3/bluetooth/bridge`. It uses explicit types rather than inferred variable declarations. Protocol decisions and function responsibilities are documented in source comments with links to Markdown chapters.

Python is used only for test automation, packet-capture comparison and packaging. Runtime build dependencies are the platform C++ compiler, standard library and Winsock/POSIX sockets.

## Hardware validation

Offline and emulator tests are prerequisites, not proof of board compatibility. [TEST_RESULTS.md](TEST_RESULTS.md) records the completed Windows and Pi upload trials and post-upload checks. The [public test summary](../docs/testing.md) distinguishes those observations from firmware tests, remaining limits and pending hosted CI.
