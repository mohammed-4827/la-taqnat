"""Generate offline personal-image test inputs; nothing is shipped in the runtime."""
import io
import struct
import sys
import zlib
from pathlib import Path
from PIL import Image
dest = Path(sys.argv[1])
dest.mkdir(exist_ok=True)
def png(image):
    stream = io.BytesIO()
    image.save(stream, format="PNG")
    return stream.getvalue()
small = png(Image.new("RGB", (25, 50), "indigo"))
(dest / "sample.png").write_bytes(small)
for size, name in [(2_000_000, "boundary.png"), (2_000_001, "oversize.png")]:
    data = b"pad\x00" + b"x" * (size - len(small) - 16)
    chunk = struct.pack(">I", len(data)) + b"tEXt" + data + struct.pack(">I", zlib.crc32(b"tEXt" + data))
    out = small[:-12] + chunk + small[-12:]
    assert len(out) == size
    (dest / name).write_bytes(out)
(dest / "pixels.png").write_bytes(png(Image.new("L", (4001, 1000))))
(dest / "dimension.png").write_bytes(png(Image.new("L", (4097, 1))))
(dest / "corrupt.jpg").write_bytes(b"not an image")
im = Image.new("RGB", (30, 60), "red")
im.paste("blue", (0, 30, 30, 60))
exif = Image.Exif()
exif[274] = 6
im.save(dest/"rotated.jpg", quality=90, exif=exif)
