"""Create tiny synthetic data to check a Linux package without a game copy."""
from __future__ import annotations

import struct
from pathlib import Path


MISSIONS = ("ConFt", "GlblData", "HK", "JOKE", "LAX1", "LAX2", "M1A1", "M2C", "M3A", "M3B", "M4A1", "Mp",
            "OV", "OVMP", "Slim", "Un")
ROOT = Path(".local/linux-smoke-data/FCopLAPD")


def bmp() -> bytes:
    pixels = b"\x40\xc0\xff\x00"  # blue, green, red, row padding
    info = struct.pack("<IiiHHIIiiII", 40, 1, 1, 1, 24, 0, len(pixels), 2835, 2835, 0, 0)
    return b"BM" + struct.pack("<IHHI", 14 + len(info) + len(pixels), 0, 0, 14 + len(info)) + info + pixels


def main() -> None:
    missions = ROOT / "missions"
    missions.mkdir(parents=True, exist_ok=True)
    for name in MISSIONS:
        (missions / name).write_bytes(b"LRTC")
    image = bmp()
    (ROOT / "febmp.bin").write_bytes(struct.pack("<I", 177) + image * 177)


if __name__ == "__main__":
    main()
