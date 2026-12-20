"""Check that the app made by bundle.py works by itself: start it without anything from the pixi
environment in reach and let it track a few generated images. Run by "pixi run bundle-check"."""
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


apps = [p for p in DIST.glob(PATTERN[platform.system()]) if p.is_file()]
if len(apps) != 1:
    sys.exit(f"expected one app in {DIST}, found {apps}")

if platform.system() == "Windows":
    root = os.environ["SystemRoot"]
    env = {"SystemRoot": root, "PATH": rf"{root}\System32;{root}", "TEMP": tempfile.gettempdir(), "TMP": tempfile.gettempdir()}
else:
    env = {"PATH": "/usr/bin:/bin", "HOME": str(Path.home())}

with tempfile.TemporaryDirectory() as folder:
    for i in range(12):  # one bright larva, 40 x 12 pixels, crawling to the right
        png(Path(folder) / f"{i}.png", 300, 200, lambda x, y: 200 if ((x - 60 - 12 * i) / 20) ** 2 + ((y - 100) / 6) ** 2 < 1 else 0)
    done = subprocess.run([str(apps[0]), "--track", folder, "--gray", "40", "--min-area", "100", "--max-area", "900"],
                          env=env, cwd=folder, capture_output=True, text=True, timeout=120)
    tables = list(Path(folder).glob("output_*/table*.csv"))
    table = tables[0].read_text() if tables else ""
    if done.returncode or "mom_x(0)" not in table:
        sys.exit(f"{apps[0]} failed (exit code {done.returncode})\n{done.stdout}\n{done.stderr}\n{table[:500]}")
print(f"{apps[0]} works by itself")
