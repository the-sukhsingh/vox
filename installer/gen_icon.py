"""Generates the Vox app icon (assets/vox.ico + assets/vox.png). Requires Pillow."""
import os
from PIL import Image, ImageDraw, ImageFilter

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(os.path.dirname(HERE), "assets")
S = 1024  # master canvas

# relative bar heights of the waveform glyph
BARS = [0.22, 0.42, 0.68, 0.92, 0.58, 0.78, 0.36, 0.20]


def gradient(size, top, bottom):
    img = Image.new("RGBA", (size, size))
    px = img.load()
    for y in range(size):
        for x in range(size):
            t = (y * 0.8 + x * 0.2) / size
            px[x, y] = tuple(int(top[i] + (bottom[i] - top[i]) * t) for i in range(3)) + (255,)
    return img


def master():
    base = gradient(S, (244, 128, 112), (190, 50, 50))
    # soft top highlight
    hl = Image.new("RGBA", (S, S), (0, 0, 0, 0))
    ImageDraw.Draw(hl).ellipse((-S * 0.3, -S * 0.75, S * 1.3, S * 0.45), fill=(255, 255, 255, 46))
    base = Image.alpha_composite(base, hl)

    # waveform bars
    glyph = Image.new("RGBA", (S, S), (0, 0, 0, 0))
    d = ImageDraw.Draw(glyph)
    n = len(BARS)
    bar_w, gap = 62, 40
    total = n * bar_w + (n - 1) * gap
    x0 = (S - total) / 2
    for i, h in enumerate(BARS):
        bh = h * 560
        x = x0 + i * (bar_w + gap)
        d.rounded_rectangle((x, S / 2 - bh / 2, x + bar_w, S / 2 + bh / 2), radius=bar_w / 2, fill=(255, 255, 255, 255))
    shadow = glyph.filter(ImageFilter.GaussianBlur(14))
    shadow = Image.composite(Image.new("RGBA", (S, S), (90, 20, 20, 90)), Image.new("RGBA", (S, S), (0, 0, 0, 0)), shadow.split()[3])
    shadow = shadow.transform((S, S), Image.AFFINE, (1, 0, 0, 0, 1, -10))
    base = Image.alpha_composite(base, shadow)
    base = Image.alpha_composite(base, glyph)

    # rounded-square mask (Windows 11 style squircle-ish radius)
    mask = Image.new("L", (S, S), 0)
    m = 56
    ImageDraw.Draw(mask).rounded_rectangle((m, m, S - m, S - m), radius=230, fill=255)
    out = Image.new("RGBA", (S, S), (0, 0, 0, 0))
    out.paste(base, (0, 0), mask)
    return out


def main():
    os.makedirs(OUT, exist_ok=True)
    img = master()
    img.resize((512, 512), Image.LANCZOS).save(os.path.join(OUT, "vox.png"))
    sizes = [16, 20, 24, 32, 40, 48, 64, 128, 256]
    frames = [img.resize((s, s), Image.LANCZOS) for s in sizes]
    frames[-1].save(os.path.join(OUT, "vox.ico"), format="ICO", sizes=[(s, s) for s in sizes], append_images=frames[:-1])
    print("wrote", OUT)


if __name__ == "__main__":
    main()
