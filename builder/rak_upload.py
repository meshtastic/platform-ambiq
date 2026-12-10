# SPDX-License-Identifier: Apache-2.0
#
# Upload through RAK's serial bootloader of the RAK11720 (RUI_BOOT_0.3_RAK11720 at 0xC000). "AT+BOOT" restarts the
# firmware into the bootloader, "AT+UPDATE" starts a transfer, then Ambiq AMOTA packets follow. Written from the
# protocol that RAK's apollo3_uart_update_script.py and ota_binary_converter.py (RAK-APOLLO3-RUI) use. Their license
# limits use to RAK products. No code was copied from them.
#
# Usage: rak_upload.py <port> <firmware.bin>

import struct
import sys
import time
import zlib

import serial

LOAD_ADDRESS = 0x14000
FRAME = 512
HEADER, DATA, VERIFY, RESET = 1, 2, 3, 4
STATUS = ("ok", "CRC error", "invalid header", "invalid length", "no buffer", "image too large", "unknown error",
          "flash write error")


def image_crc(data):
    """CRC-32 that the bootloader checks over the image: polynomial 0x1EDC6F41, MSB first, start 0, no final XOR."""
    table = []
    for i in range(256):
        c = i << 24
        for _ in range(8):
            c = ((c << 1) ^ 0x1EDC6F41 if c & 0x80000000 else c << 1) & 0xFFFFFFFF
        table.append(c)
    crc = 0
    for b in data:
        crc = ((crc << 8) & 0xFFFFFFFF) ^ table[(crc >> 24) ^ b]
    return crc


def command(port, cmd, data=b""):
    # Length counts the data and the CRC. The packet CRC is the usual zlib one.
    port.write(struct.pack("<HB", len(data) + 4, cmd) + data + struct.pack("<I", zlib.crc32(data)))
    size = 8 if cmd in (HEADER, DATA) else 4
    reply = port.read(size)
    if cmd == RESET:
        return  # the bootloader may restart before it answers
    if len(reply) != size or reply[2] != cmd or reply[3]:
        status = STATUS[reply[3]] if len(reply) == size and reply[3] < len(STATUS) else reply.hex() or "no answer"
        sys.exit("command %d failed: %s" % (cmd, status))


def main(port_name, path):
    with open(path, "rb") as f:
        app = f.read()
    header = struct.pack("<12I", 0, LOAD_ADDRESS, len(app), image_crc(app), 0, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF,
                         0, 0, 0, 0xFFFFFFFF)
    with serial.Serial(port_name, 115200, timeout=8) as port:
        # The first AT+BOOT goes to the firmware, which restarts into the bootloader. RAK's tool waits as long.
        for line in (b"AT+BOOT\r\n", b"AT+BOOT\r\n", b"AT+UPDATE\r\n"):
            port.write(line)
            time.sleep(2)
        answer = port.read(port.in_waiting).decode(errors="replace").split()
        print(" ".join(answer))
        command(port, HEADER, header)
        for offset in range(0, len(app), FRAME):
            command(port, DATA, app[offset:offset + FRAME])
            print("\r%d of %d bytes" % (min(offset + FRAME, len(app)), len(app)), end="", flush=True)
        print()
        command(port, VERIFY)
        command(port, RESET)
    print("done")


if __name__ == "__main__":
    if len(sys.argv) != 3:
        sys.exit("usage: rak_upload.py <port> <firmware.bin>")
    main(sys.argv[1], sys.argv[2])
