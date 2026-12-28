# SPDX-License-Identifier: 0BSD
"""Build the GameHub_R-A dual-screen homebrew fixture without a DS SDK."""

import argparse
from pathlib import Path
import struct
import subprocess
from tempfile import TemporaryDirectory


def crc16(data):
    crc = 0xFFFF
    for byte in data:
        crc ^= byte
        for _ in range(8):
            crc = (crc >> 1) ^ 0xA001 if crc & 1 else crc >> 1
    return crc


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("output", type=Path, help="Path to a new .nds file")
    parser.add_argument("--assembler", default="arm-none-eabi-as")
    parser.add_argument("--objcopy", default="arm-none-eabi-objcopy")
    args = parser.parse_args()
    source = Path(__file__).with_name("dual-screen.S")

    with TemporaryDirectory(prefix="gamehub-fixture-") as temporary:
        obj = Path(temporary) / "dual-screen.o"
        raw = Path(temporary) / "dual-screen.bin"
        subprocess.run([args.assembler, "-o", obj, source], check=True)
        subprocess.run(
            [args.objcopy, "-O", "binary", "-j", ".rom", obj, raw],
            check=True,
        )
        image = bytearray(raw.read_bytes())

    struct.pack_into("<H", image, 0x15C, crc16(image[0xC0:0x15C]))
    struct.pack_into("<H", image, 0x15E, crc16(image[:0x15E]))
    with args.output.open("xb") as output:
        output.write(image)


if __name__ == "__main__":
    main()
