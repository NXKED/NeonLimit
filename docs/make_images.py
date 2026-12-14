"""Renders the README images with dist/NeonUsage.exe. Needs Pillow. Nothing is captured from the screen."""
import os, shutil, subprocess, tempfile
from PIL import Image, ImageDraw, ImageFont
HERE = os.path.dirname(os.path.abspath(__file__))
EXE = os.path.join(HERE, "..", "dist", "NeonUsage.exe")
NAMES = "small medium large rings tubes city batteries digital".split()
BG, FRAMES, K = "#0d1117", 72, 3
font = ImageFont.truetype("segoeui.ttf", 17)


def render(p5, p7, frames=1, **settings):
    """{design: [frames]}, rendered by a copy of the EXE with its own settings."""
    with tempfile.TemporaryDirectory() as d:
        exe = shutil.copy(EXE, os.path.join(d, "NeonUsage.exe"))
        with open(os.path.join(d, "NeonUsage.ini"), "w", encoding="utf-16") as f:
            f.write("[NeonUsage]\n" + "".join(f"{k}={v}\n" for k, v in {"language": "en", **settings}.items()))
        subprocess.run([exe, "--shots", d, str(p5), str(p7), str(frames)], check=True)
        load = lambda n: Image.open(os.path.join(d, n + ".png")).convert("RGBA").copy()
        out = {n: [load(f"{n}{i:03d}" if frames > 1 else n) for i in range(frames)] for n in NAMES}
        out["card"] = [load("card")]
        return out


def big(im, k=K):  # small is drawn with half as many pixels
    k *= 44 // im.height
    return im.resize((im.width * k, im.height * k), Image.NEAREST)


def save_gif(frames, name):
    pal = frames[0].quantize(256, dither=Image.Dither.NONE)
    q = [f.quantize(palette=pal, dither=Image.Dither.NONE) for f in frames]
    q[0].save(os.path.join(HERE, name), save_all=True, append_images=q[1:], duration=80, loop=0, optimize=True)


s = render(42, 68, FRAMES)
rows = [["medium", "large", "digital"], ["small", "rings", "city"], ["tubes", "batteries"]]
W, GAP, ROW = 800, 24, 44 * K + 40
frames = []
for i in range(FRAMES):
    im = Image.new("RGB", (W, ROW * len(rows)), BG); d = ImageDraw.Draw(im)
    for y, row in enumerate(rows):
        pics = [big(s[n][i]) for n in row]
        x = (W - sum(p.width for p in pics) - GAP * (len(pics) - 1)) // 2
        for n, p in zip(row, pics):
            im.paste(p, (x, y * ROW + 4), p)
            d.text((x + p.width / 2, y * ROW + 44 * K + 18), n.capitalize(), "#c9d1d9", font, anchor="mm")
            x += p.width + GAP
    frames.append(im)
save_gif(frames, "designs.gif")

pairs = [("22E6FF", "A46BFF"), ("FF3FA4", "22E6FF"), ("53FF9A", "FFD23F"), ("FF7A2F", "FF3FA4")]
pics = [big(render(42, 68, color5h=a, color7d=b)["medium"][0]) for a, b in pairs] + [big(render(80, 94)["medium"][0])]
im = Image.new("RGB", (sum(p.width for p in pics) + 12 * (len(pics) - 1), pics[0].height), BG); x = 0
for p in pics: im.paste(p, (x, 0), p); x += p.width + 12
im.save(os.path.join(HERE, "colors.png"), optimize=True)

card = s["card"][0]
im = Image.new("RGB", card.size, BG); im.paste(card, (0, 0), card)
im.save(os.path.join(HERE, "card.png"), optimize=True)
for n in ("designs.gif", "colors.png", "card.png"):
    p = os.path.join(HERE, n); print(n, Image.open(p).size, os.path.getsize(p) // 1024, "KB")
