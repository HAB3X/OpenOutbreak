#!/usr/bin/env python3
"""A video from headless snapshots: each picture (a PNG the runtime's --snapshots wrote) with a caption on it, held for a moment, stitched with ffmpeg.

    file3_video.py OUT.mp4 LIST.tsv [--seconds 1.2] [--size 1280x720]

LIST.tsv: one line a picture, "PATH<TAB>CAPTION" (a second caption after another tab is drawn smaller under the first). Pictures that do not exist are skipped
(and named on stderr). H.264, 30 frames a second, no sound. Needs Pillow and ffmpeg (/opt/homebrew/bin/ffmpeg)."""
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

from PIL import Image, ImageDraw, ImageFont

FFMPEG = "/opt/homebrew/bin/ffmpeg"
FONT = "/System/Library/Fonts/Supplemental/Arial Bold.ttf"


def frame(path, captions, size):
    picture = Image.open(path).convert("RGB")
    canvas = Image.new("RGB", size, (6, 8, 14))
    scale = min(size[0] / picture.width, size[1] / picture.height)
    resized = picture.resize((int(picture.width * scale), int(picture.height * scale)), Image.LANCZOS)
    canvas.paste(resized, ((size[0] - resized.width) // 2, (size[1] - resized.height) // 2))
    draw = ImageDraw.Draw(canvas, "RGBA")
    draw.rectangle((0, size[1] - 84, size[0], size[1]), fill=(8, 10, 18, 215))
    draw.rectangle((0, size[1] - 86, size[0], size[1] - 84), fill=(255, 176, 56, 255))
    big, small = ImageFont.truetype(FONT, 34), ImageFont.truetype(FONT, 20)
    draw.text((28, size[1] - 78), captions[0], font=big, fill=(236, 240, 250))
    if len(captions) > 1:
        draw.text((30, size[1] - 36), captions[1], font=small, fill=(150, 160, 182))
    return canvas


def main(argv):
    if len(argv) < 3:
        print(__doc__)
        return 1
    out, listing = argv[1], argv[2]
    seconds = float(argv[argv.index("--seconds") + 1]) if "--seconds" in argv else 1.2
    size = tuple(int(v) for v in argv[argv.index("--size") + 1].split("x")) if "--size" in argv else (1280, 720)
    rows = [line.rstrip("\n").split("\t") for line in Path(listing).read_text().splitlines() if line.strip()]
    folder = Path(tempfile.mkdtemp(prefix="file3video"))
    try:
        n = 0
        for row in rows:
            if not Path(row[0]).exists():
                print(f"missing: {row[0]}", file=sys.stderr)
                continue
            frame(row[0], row[1:] or [""], size).save(folder / f"f{n:05d}.png")
            n += 1
        if n == 0:
            raise SystemExit("no pictures")
        subprocess.run([FFMPEG, "-y", "-loglevel", "error", "-framerate", f"{1 / seconds:g}", "-i", str(folder / "f%05d.png"), "-vf",
                        "format=yuv420p", "-r", "30", "-c:v", "libx264", "-crf", "20", "-movflags", "+faststart", out], check=True)
        print(f"{out}: {n} pictures, {n * seconds:.0f} s")
    finally:
        shutil.rmtree(folder, ignore_errors=True)
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
