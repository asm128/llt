# Original ESP32 build data

This standalone `llt` project has no Visual Studio solution or project. `build.json` owns the target, tool names, file roles, and tested release arguments. `build.bat` asks LLC's `jen.exe` to resolve those values, then invokes the Xtensa compiler and native `espflash` image packer. Device code does not link Arduino or ESP-IDF runtime libraries.

## Get the tools

On Windows x64, run `download-tools.bat` to download and extract the pinned [Espressif Xtensa GCC 14.2.0 toolchain](https://docs.espressif.com/projects/esp-idf/en/v5.5.6/esp32/api-guides/tools/idf-tools.html) and [espflash 4.7.0](https://github.com/esp-rs/espflash/releases/tag/v4.7.0). The batch file checks each archive's SHA256 before extraction. `download-tools.bat espflash` fetches only the smaller image tool. These tools stay in the ignored `tools/` folder. You can also use tools already installed elsewhere.

Set `JEN_EXE` to an existing `jen.exe` from the LLC build, or put it on `PATH`. Set `ESP32_CC` to the extracted `xtensa-esp32-elf-gcc.exe` and `ESPFLASH_EXE` to the extracted `espflash.exe`, or put those executables on `PATH`. The build data contains tool names, not installation paths.

## Build

From any current directory, run `esp32_bare\build.bat`. For the verified build I set `JEN_EXE`, `ESP32_CC`, and `ESPFLASH_EXE` to the locally installed executables and ran the batch file from `D:\enterprise`.

JEN reads `build.json` and resolves an expression such as `{tools.cc}|{files.source}|{args.release}`. The batch file stores its full resolved line in `build/resolved.txt`, compiles `main.c` with `link.ld`, then packs the ELF as `build/probe.bin`. It prints the binary size and SHA256. The verified output is 400 bytes, SHA256 `7db0c7dece3d8e10b3a44ba3ab8d46cf3eb61e4bba839223e244dc5639429e9c`.

`script.exe` has a different role: it applies a JSON value patch and emits modified JSON. This project does not need to patch its build specification during a build.

The app is a ROM UART probe. It requires a compatible second-stage bootloader already on the board. No SPI/I2C runtime, hardware boot check, or flash write is part of this project yet.
