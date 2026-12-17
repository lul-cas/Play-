import sys, glob, os
from PIL import Image
d, prefix = sys.argv[1], sys.argv[2] if len(sys.argv) > 2 else ""
files = sorted(glob.glob(os.path.join(d, prefix + "*.jpg")))[:12]
w, h = 400, 300
columns = 3
rows = (len(files) + columns - 1) // columns
out = Image.new("RGB", (w * columns, h * rows))
for i, f in enumerate(files): out.paste(Image.open(f).resize((w, h)), ((i % columns) * w, (i // columns) * h))
out.save(os.path.join(d, "mosaico.png"))
print([os.path.basename(f) for f in files])
