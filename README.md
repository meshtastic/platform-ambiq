# Ambiq Apollo: development platform for PlatformIO

Arduino on the Ambiq Apollo3 Blue and Apollo510 series, with the core from `Ambiq_Arduino`. Builds with PlatformIO and pioarduino 6.2.0.

**Status:** the examples compile for all boards and work in an emulator for the RAK11720. Nothing has run on hardware, and the upload protocols are untested.

| Board ID | SoC | Upload |
|---|---|---|
| `rak11720` | Apollo3 Blue | `jlink`, `pyocd` |
| `apollo510_evb` | Apollo510 | `jlink` |
| `apollo510dL_evb` | Apollo510D Lite | `jlink` |

The J-Link 9.20 that PlatformIO installs does not know the Apollo510D Lite (`AP510DLA-CBR`). That board needs a newer J-Link.

There is no `erase` target. A chip erase could destroy the factory radio firmware of the Apollo510 Lite series.

## Examples

| Example | Shows |
|---|---|
| `blink` | LED |
| `hello` | `Serial`, and that tick, `millis()` and `micros()` agree. No output on the Apollo510 boards yet |
| `deepsleep` | Deep sleep current of a RAK11722, with the radio asleep |
| `pin_interrupt` | `attachInterrupt()` and a task that waits for it, without a wire |
| `analog` | Battery voltage of a RAK11722 |
| `random` | `random()`, and `getentropy()` for keys. Also prints raw noise samples |
| `spi_loopback` | Endurance test for SPI, needs one wire |
| `i2c_scan` | Lists the devices on the I2C bus |
| `littlefs` | Counts its starts in a file. **Formats an area with factory data of RAK, back it up before** |
| `lora_listen` | Prints the header of each packet from Meshtastic nodes on the default channel. Never transmits |
| `lora_pingpong` | Two nodes answer each other, with CAD before sending and receive in duty cycle. Also builds for a RAK4631 as the peer |

Clone this repo and `Ambiq_Arduino` (with submodules) next to each other:

```
pio run -d platform-ambiq/examples/hello -e rak11720
```
