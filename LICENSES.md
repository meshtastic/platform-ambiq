# Licenses

This repo contains build scripts, board definitions and examples. Only the examples are linked into firmware.

| Component | License |
|---|---|
| This repo. Parts of `builder/` and `platform.py` derive from PlatformIO's platform scripts through [`platform-nordicnrf54`](https://github.com/meshtastic/platform-nordicnrf54) | Apache-2.0 |
| `builder/rak_upload.py`. Own code, written from the upload protocol of RAK's scripts in RAK-APOLLO3-RUI. Uses protocol facts only, no code | Apache-2.0 |

It installs these packages:

| Package | License | Linked into firmware |
|---|---|---|
| `framework-arduinoambiq` | see `LICENSES.md` there | yes |
| `framework-cmsis` | Apache-2.0 | yes, headers |
| `toolchain-gccarmnoneeabi` | GPL-2.0-or-later, libraries with the GCC runtime exception or BSD style | libraries only |
| `tool-jlink` | SEGGER license, host tool | no |

`examples/ble_peripheral/ble_check.py` runs on the PC only and uses bleak (MIT) and the Windows Runtime bindings (MIT). Nothing of it is linked into firmware.

The examples `lora_listen` and `lora_pingpong` download a library through `lib_deps`:

| Library | License | Linked into firmware |
|---|---|---|
| RadioLib 7.8.1, the commit Meshtastic pins | MIT. `src/protocols/SSDV/SSDV.*` is GPL-3.0 and excluded with `RADIOLIB_EXCLUDE_SSDV`; `src/utils/ReedSolomon.*` is LGPL and has no user then | yes, those two examples only |
