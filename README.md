# Ambiq Apollo: development platform for PlatformIO

Arduino on the Ambiq Apollo3 Blue and Apollo510 series, with the core from `Ambiq_Arduino`. Builds with PlatformIO and pioarduino 6.2.0.

**Status:** `blink` and `hello` compile for all boards, the other examples for the RAK11720 only. In an emulator of the RAK11720 all examples but `blink` and `ble_peripheral` run. On the board, as of 2026-12-10: uploads over USB with `rak`, the radio examples, `ble_peripheral`, `random` and `deepsleep`. J-Link and pyOCD uploads are untested.

| Board ID | SoC | Upload |
|---|---|---|
| `rak11720` | Apollo3 Blue | `rak` (default, USB serial), `jlink`, `pyocd` |
| `apollo510_evb` | Apollo510 | `jlink` |
| `apollo510dL_evb` | Apollo510D Lite | `jlink` |

`rak` uploads over the CH340 of the RAK11722 through RAK's factory bootloader, with `builder/rak_upload.py`. It sends `AT+BOOT`, which RAK's firmware and this core both answer by restarting into the bootloader. Only a sketch with `Serial` open answers. One that never calls `Serial.begin()`, has called `Serial.end()`, hangs before `Serial.begin()`, or runs with interrupts off does not. Then only SWD or Ambiq's ROM bootloader (BOOT pin) can replace it.

`pyocd` uploads need `pyocd` on the PATH (`pip install pyocd`). The platform does not install it.

The J-Link 9.20 that PlatformIO installs does not know the Apollo510D Lite (`AP510DLA-CBR`). That board needs a newer J-Link.

There is no `erase` target. A chip erase could destroy the factory radio firmware of the Apollo510 Lite series.

## Usage

In the `platformio.ini` of a project:

```ini
[env:rak11720]
platform = https://github.com/meshtastic/platform-ambiq.git#v0.1.1
framework = arduino
board = rak11720
```

The platform installs the core itself. No `platform_packages` line is needed.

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
| `lora_listen` | Prints the header of each packet from Meshtastic nodes on the default channel. Never transmits. EU_868 LongFast at 869.525 MHz, other regions with `-DREGION_US` or `-DREGION_EU_866` in `build_flags` |
| `lora_pingpong` | Two nodes answer each other, with CAD before sending and receive in duty cycle. Also builds for a RAK4631 as the peer. EU_868 LongFast at 869.525 MHz, other regions with `-DREGION_US` or `-DREGION_EU_866` in `build_flags` |
| `ble_peripheral` | The GATT service of Meshtastic on NimBLE-Arduino, pairing with a PIN. RAK11720 only. `ble_check.py` tests it from a Windows PC. `NimBLEDevice::init()` mounts `InternalFS` for the bonds. **This formats an area with factory data of RAK on first use, back it up before** |

The examples build only from clones of this repo and `Ambiq_Arduino` next to each other. Their `platformio.ini` takes both through `symlink://`.

```
git clone https://github.com/meshtastic/platform-ambiq
git clone --recurse-submodules --shallow-submodules https://github.com/meshtastic/Ambiq_Arduino
pio run -d platform-ambiq/examples/hello -e rak11720
```
