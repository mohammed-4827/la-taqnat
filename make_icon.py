"""Package the approved paper doorway emblem for Windows. Run from any directory."""
from pathlib import Path
from PIL import Image, ImageDraw, ImageFilter

root = Path(__file__).resolve().parent
art = Image.open(root / "design" / "doorway.png").convert("RGBA")
# The approved square contains a wordmark below the circular emblem.
# Retain that wordmark as live UI text and use only the emblem for the icon.
art = art.crop((177, 54, 1067, 944))
mask = Image.new("L", art.size, 0)
ImageDraw.Draw(mask).ellipse((1, 1, 888, 888), fill=255)
art.putalpha(mask)
sizes = (16, 24, 32, 48, 64, 96, 128, 256)
frames = []
for size in sizes:
    frame = art.resize((size, size), Image.Resampling.LANCZOS)
    if size <= 48:
        frame = frame.filter(ImageFilter.UnsharpMask(radius=0.65, percent=120, threshold=3))
    frames.append(frame)
frames[-1].save(root / "app.ico", sizes=[(n, n) for n in sizes], append_images=frames[:-1])
