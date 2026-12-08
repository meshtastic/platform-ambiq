# Ambiq Apollo: development platform for PlatformIO

Arduino on the Ambiq Apollo3 Blue and Apollo510 series, with the core from `Ambiq_Arduino`. Builds with PlatformIO and pioarduino 6.2.0.

**Status:** scaffolding. Blink compiles for all boards. Nothing has run on hardware, and the upload protocols are untested.

| Board ID | SoC | Upload |
|---|---|---|
| `rak11720` | Apollo3 Blue | `jlink`, `pyocd` |
| `apollo510_evb` | Apollo510 | `jlink` |
| `apollo510dL_evb` | Apollo510D Lite | `jlink` |

The J-Link 9.20 that PlatformIO installs does not know the Apollo510D Lite (`AP510DLA-CBR`). That board needs a newer J-Link.

There is no `erase` target. A chip erase could destroy the factory radio firmware of the Apollo510 Lite series.

## Build the example

Clone this repo and `Ambiq_Arduino` (with submodules) next to each other:

```
pio run -d platform-ambiq/examples/blink -e rak11720
```
