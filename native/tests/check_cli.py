"""Validate the headless CLI's actual exit codes and ROM input handling."""

import hashlib
from pathlib import Path
import struct
import subprocess
import sys
from tempfile import TemporaryDirectory

from fixtures.build_dual_screen import crc16


def check_case(runner, name, args, code, text):
    result = subprocess.run(
        [runner, *args], capture_output=True, text=True, timeout=25, check=False
    )
    output = result.stdout + result.stderr
    if result.returncode != code or text not in output:
        raise RuntimeError(f"{name}: exit={result.returncode}, expected={code}\n{output}")
    print(f"{name}: exit={code}")


def change_header(path, rom, offset, fmt, value):
    changed = bytearray(rom)
    struct.pack_into(fmt, changed, offset, value)
    struct.pack_into("<H", changed, 0x15E, crc16(changed[:0x15E]))
    path.write_bytes(changed)


def main():
    runner = sys.argv[1]
    fixture = Path(sys.argv[2])
    rom = fixture.read_bytes()
    expected_hash = "98c1965b6295ceff8aacf2628155004c6b86a104bfb3ec7e6dcc633dadc4aeda"
    if hashlib.sha256(rom).hexdigest() != expected_hash:
        raise RuntimeError("fixture hash mismatch")

    with TemporaryDirectory(prefix="gamehub-cli-") as temporary:
        folder = Path(temporary)
        truncated = folder / "truncated.nds"
        truncated.write_bytes(rom[:128])
        empty = folder / "empty.nds"
        empty.touch()
        wrong_crc = folder / "wrong-crc.nds"
        wrong_crc.write_bytes(bytes([rom[0] ^ 1]) + rom[1:])
        wrong_size = folder / "missing-program.nds"
        change_header(wrong_size, rom, 0x2C, "<I", 0)
        wrong_entry = folder / "invalid-entry.nds"
        change_header(wrong_entry, rom, 0x34, "<I", 0)
        unsupported_mode = folder / "unsupported-mode.nds"
        change_header(unsupported_mode, rom, 0x12, "<B", 3)

        check_case(runner, "no ROM", [], 2, "usage:")
        check_case(runner, "short fixture test", [fixture, "299", "--verify-dual-screen"], 2, "usage:")
        check_case(runner, "missing file", [folder / "missing.nds"], 3, "status=3 operation=load_rom")
        check_case(runner, "directory", [folder], 3, "status=3 operation=load_rom")
        for path in (truncated, empty, wrong_crc, wrong_size, wrong_entry):
            check_case(runner, path.stem, [path], 3, "status=4 operation=load_rom")
        check_case(runner, "unsupported mode", [unsupported_mode], 3, "status=8 operation=load_rom")

        unicode_path = folder / "duas-telas-ç.nds"
        unicode_path.write_bytes(rom)
        check_case(runner, "UTF-8 path", [unicode_path, "1"], 0, "mode=frames frames=1")
        if unicode_path.read_bytes() != rom:
            raise RuntimeError("ROM was modified by loading or running it")


if __name__ == "__main__":
    main()
