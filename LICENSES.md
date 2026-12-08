# Licenses

This repo contains build scripts and board definitions. Nothing in it is linked into firmware.

| Component | License |
|---|---|
| This repo. Parts of `builder/` and `platform.py` derive from PlatformIO's platform scripts through `platform-nordicnrf54` | Apache-2.0 |

It installs these packages:

| Package | License | Linked into firmware |
|---|---|---|
| `framework-arduinoambiq` | see `LICENSES.md` there | yes |
| `framework-cmsis` | Apache-2.0 | yes, headers |
| `toolchain-gccarmnoneeabi` | GPL-2.0-or-later, libraries with the GCC runtime exception or BSD style | libraries only |
| `tool-jlink` | SEGGER license, host tool | no |
