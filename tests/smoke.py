"""Generate an uncompressed Bayer DNG; run the packaged Windows executable offline."""
from pathlib import Path
import os
import struct
import subprocess
import sys
import tempfile


def dng(path):
    width, height = 320, 240
    tags = {}

    def put(tag, kind, values):
        unit = {1: "B", 2: "B", 3: "H", 4: "I", 5: "I", 10: "i"}[kind]
        n = len(values) // (2 if kind in (5, 10) else 1)
        tags[tag] = (kind, n, struct.pack("<" + unit * len(values), *values))

    for tag, value in [(254, 0), (256, width), (257, height), (273, 0),
                       (278, height), (279, 2 * width * height), (50717, 65535)]:
        put(tag, 4, [value])
    for tag, value in [(258, 16), (259, 1), (262, 32803), (274, 1), (277, 1),
                       (284, 1), (50778, 21)]:
        put(tag, 3, [value])
    put(271, 2, b"cqdsraw\0")
    put(272, 2, b"Test Camera\0")
    put(33421, 3, [2, 2])
    put(33422, 1, [0, 1, 1, 2])
    put(50706, 1, [1, 4, 0, 0])
    put(50707, 1, [1, 1, 0, 0])
    put(50708, 2, b"cqdsraw Test Camera\0")
    put(50721, 10, [1, 1, 0, 1, 0, 1, 0, 1, 1, 1, 0, 1, 0, 1, 0, 1, 1, 1])
    put(50728, 5, [1, 1, 1, 1, 1, 1])
    extra_start = 14 + len(tags) * 12
    table = bytearray(b"II*\0\x08\0\0\0" + struct.pack("<H", len(tags)))
    extra = bytearray()
    for tag, (kind, count, data) in sorted(tags.items()):
        table.extend(struct.pack("<HHI", tag, kind, count))
        if tag == 273:
            strip = len(table)
        if len(data) <= 4:
            table.extend(data.ljust(4, b"\0"))
        else:
            table.extend(struct.pack("<I", extra_start + len(extra)))
            extra.extend(data)
            if len(extra) % 2:
                extra.append(0)
    table.extend(bytes(4) + extra)
    struct.pack_into("<I", table, strip, len(table))
    for y in range(height):
        for x in range(width):
            table.extend(struct.pack("<H", 500 + (x * 113 + y * 241) % 55000))
    path.write_bytes(table)


def test(exe):
    with tempfile.TemporaryDirectory() as tmp:
        base = Path(tmp)
        src = base / "测试 相片.dng"
        dng(src)
        original = src.read_bytes()

        def run(target, quality, expected=0):
            p = subprocess.run([exe, "--convert", src, base / target, str(quality)], timeout=60)
            assert p.returncode == expected, (target, p.returncode)
            return (base / target).read_bytes() if expected in (0, 4) else None

        high = run("photo.jpg", 100)
        low = run("small.jpg", 0)
        png = run("photo.png", 100)
        assert high.startswith(b"\xff\xd8") and high.endswith(b"\xff\xd9") and len(high) > len(low)
        assert png[:8] == b"\x89PNG\r\n\x1a\n" and png[24:26] == bytes([16, 2])
        assert struct.unpack(">II", png[16:24]) == (320, 240)
        assert run("photo.jpg", 50, 4) == high and original == src.read_bytes()
        run("invalid.jpg", 101, 1)
        src.write_bytes(b"broken")
        run("invalid.jpg", 100, 2)
        assert not (base / "invalid.jpg").exists()
        print("Passed JPG, PNG16, Unicode, quality, invalid input and overwrite checks.")


if __name__ == "__main__":
    test(Path(sys.argv[1]).resolve())
