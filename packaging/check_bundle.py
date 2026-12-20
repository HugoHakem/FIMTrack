"""Check that the app made by bundle.py works by itself: start it without anything from the pixi
environment in reach and let it track a few generated images and a video. Run by "pixi run bundle-check"."""
import os
import platform
import struct
import subprocess
import sys
import tempfile
import zlib
from pathlib import Path

DIST = Path(__file__).resolve().parent.parent / "dist"
PATTERN = {"Darwin": "FIMTrack.app/Contents/MacOS/FIMTrack", "Linux": "FIMTrack-*/FIMTrack", "Windows": "FIMTrack-*/FIMTrack.exe"}


def png(path, width, height, pixel):
    def chunk(kind, data):
        return struct.pack(">I", len(data)) + kind + data + struct.pack(">I", zlib.crc32(kind + data))

    rows = b"".join(b"\0" + bytes(pixel(x, y) for x in range(width)) for y in range(height))
    path.write_bytes(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", width, height, 8, 0, 0, 0, 0))
                     + chunk(b"IDAT", zlib.compress(rows)) + chunk(b"IEND", b""))


def avi(path, width, height, fps, frames):
    """Uncompressed 8 bit RGB video; `frames` are functions like the `pixel` of png()."""
    def chunk(kind, data):
        return kind + struct.pack("<I", len(data)) + data + b"\0" * (len(data) % 2)

    size = width * height * 3  # width is a multiple of 4: rows need no padding
    images = [b"".join(bytes([pixel(x, y)]) * 3 for y in reversed(range(height)) for x in range(width)) for pixel in frames]
    main = struct.pack("<14I", 1000000 // fps, size * fps, 0, 0x10, len(images), 0, 1, size, width, height, 0, 0, 0, 0)
    stream = b"vidsDIB " + struct.pack("<IHHIIIIIIII4H", 0, 0, 0, 0, 1, fps, 0, len(images), size, 0xFFFFFFFF, 0, 0, 0, width, height)
    bitmap = struct.pack("<IiiHHIIiiII", 40, width, height, 1, 24, 0, size, 0, 0, 0, 0)
    header = b"hdrl" + chunk(b"avih", main) + chunk(b"LIST", b"strl" + chunk(b"strh", stream) + chunk(b"strf", bitmap))
    movie, index = b"movi", b""
    for image in images:
        index += b"00db" + struct.pack("<III", 0x10, len(movie), size)
        movie += chunk(b"00db", image)
    path.write_bytes(chunk(b"RIFF", b"AVI " + chunk(b"LIST", header) + chunk(b"LIST", movie) + chunk(b"idx1", index)))


apps = [p for p in DIST.glob(PATTERN[platform.system()]) if p.is_file()]
if len(apps) != 1:
    sys.exit(f"expected one app in {DIST}, found {apps}")

if platform.system() == "Windows":
    root = os.environ["SystemRoot"]
    env = {"SystemRoot": root, "PATH": rf"{root}\System32;{root}", "TEMP": tempfile.gettempdir(), "TMP": tempfile.gettempdir()}
else:
    env = {"PATH": "/usr/bin:/bin", "HOME": str(Path.home())}

if not any("avcodec" in p.name for p in DIST.rglob("*")):
    sys.exit("the app has no FFmpeg: most videos would not open")

# one bright larva, 40 x 12 pixels, crawling to the right
larva = [lambda x, y, i=i: 200 if ((x - 60 - 12 * i) / 20) ** 2 + ((y - 100) / 6) ** 2 < 1 else 0 for i in range(12)]
for kind in ("images", "video"):
    with tempfile.TemporaryDirectory(prefix="Müller ") as folder:  # accents and spaces must work
        target = Path(folder)
        if kind == "images":
            for i, pixel in enumerate(larva):
                png(target / f"{i}.png", 300, 200, pixel)
        else:
            target = target / "larva.avi"
            avi(target, 300, 200, 25, larva)
        done = subprocess.run([str(apps[0]), "--track", str(target), "--gray", "40", "--min-area", "100", "--max-area", "900"],
                              env=env, cwd=folder, capture_output=True, encoding="utf-8", errors="replace", timeout=120)
        tables = list(Path(folder).rglob("table*.csv"))
        table = tables[0].read_text() if tables else ""
        if done.returncode or "mom_x(0)" not in table or "12 images" not in done.stdout or (kind == "video" and "at 25 fps" not in done.stdout):
            sys.exit(f"{apps[0]} failed with {kind} (exit code {done.returncode})\n{done.stdout}\n{done.stderr}\n{table[:500]}")
print(f"{apps[0]} works by itself")
