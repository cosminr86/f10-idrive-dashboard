# Build an app's iDrive screens with its own build code and compose a preview picture (full screen and split screen).
# usage: python tools/preview.py car-f10 <out.png> "model=imageId,..."   ("" keeps the pictures of the description)
import io, sys, tempfile
from pathlib import Path
from PIL import Image
root = Path(__file__).resolve().parents[1]
app = sys.argv[1]
for p in ("tools/build", "platform/sport-page/panel", f"apps/{app}/panel"):
    sys.path.insert(0, str(root / p))
sys.dont_write_bytecode = True
from layout import Panel
panel = Panel()
with tempfile.TemporaryDirectory() as tmp:
    images = {i: Image.open(io.BytesIO(d)).convert("RGBA") for i, d in panel.generate(Path(tmp) / "p.xml")}
    xml_size = (Path(tmp) / "p.xml").stat().st_size
over = dict(tuple(map(int, kv.split("="))) for kv in sys.argv[3].split(",") if kv)
def render(split):
    out = Image.new("RGBA", (690 if split else 1024, 374), "#07090c")
    for model, (size, places) in panel.spots.items():
        if split not in places: continue
        node = panel.tree.find(f".//imageIdModel[@id='{model}']")
        x, y = places[split]
        out.alpha_composite(images[over.get(model, int(node.get("imageId")))], (x - 4, y - 8))
    return out
sheet = Image.new("RGBA", (1024, 374 * 2 + 12), "#22252a")
sheet.paste(render(False), (0, 0)); sheet.paste(render(True), (0, 386))
sheet.convert("RGB").save(sys.argv[2])
print(app, "images:", min(images), max(images), len(images), "xml:", xml_size, "bytes")
