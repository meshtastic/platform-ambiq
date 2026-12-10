# Agent guide

PlatformIO platform for Ambiq Apollo. It holds no firmware source.

| Change | Goes in |
|---|---|
| Compiler flags, include paths, which HAL files are compiled | `builder/frameworks/arduino.py` |
| Image formats, upload | `builder/main.py` |
| Board data: SoC, memory sizes, debug target | `boards/*.json` |
| Toolchain and package versions | `platform.json` |
| C and C++ code, linker scripts, pins | `Ambiq_Arduino` |

## Rules

- `upload.maximum_size` and `maximum_ram_size` in a board file must match the linker script of its SoC in `Ambiq_Arduino`.
- `platform.json` pins the core by git tag. A fix in the core needs a new tag there, a new pin here and a new platform version. The URL must stay a `.git` URL, because archive URLs do not contain the submodules.
- Must work with upstream PlatformIO and with pioarduino.
- Do not add an `erase` target, see `README.md`.
- No em dashes in docs or comments. No AI attribution in commits.
