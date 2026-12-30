"""Generate crisp blue '倉' launcher icons for Cangjie+ Android APK."""

from pathlib import Path
from PIL import Image, ImageDraw, ImageFont


OUT_RES = Path(__file__).resolve().parent / "res"
BG_COLOR = (47, 93, 140, 255)       # #2F5D8C (matches Linux/Windows Cangjie+ icon)
FG_COLOR = (255, 255, 255, 255)

FONT_CANDIDATES = [
    r"C:\Windows\Fonts\msjhbd.ttc",
    r"C:\Windows\Fonts\NotoSansTC-Bold.otf",
    r"C:\Windows\Fonts\kaiu.ttf",
    "/usr/share/fonts/opentype/noto/NotoSansCJK-Bold.ttc",
]


def load_font(size: int) -> ImageFont.FreeTypeFont:
    for path in FONT_CANDIDATES:
        if Path(path).is_file():
            return ImageFont.truetype(path, size=size)
    raise FileNotFoundError("No CJK Bold font found for icon generation")


def draw_centered_char(img: Image.Image, text: str, font_size: int, y_offset: int = 0) -> None:
    draw = ImageDraw.Draw(img)
    font = load_font(font_size)
    bbox = draw.textbbox((0, 0), text, font=font)
    tw = bbox[2] - bbox[0]
    th = bbox[3] - bbox[1]
    x = (img.width - tw) / 2 - bbox[0]
    y = (img.height - th) / 2 - bbox[1] + y_offset
    draw.text((x, y), text, font=font, fill=FG_COLOR)


def render_square_icon(size: int) -> Image.Image:
    # Render at 4x for crisp antialiasing
    hi = size * 4
    img = Image.new("RGBA", (hi, hi), (0, 0, 0, 0))
    draw = ImageDraw.Draw(img)
    pad = int(hi * 0.06)
    radius = int(hi * 0.22)
    draw.rounded_rectangle([pad, pad, hi - pad, hi - pad], radius=radius, fill=BG_COLOR)
    draw_centered_char(img, "倉", int(hi * 0.58))
    return img.resize((size, size), Image.Resampling.LANCZOS)


def render_round_icon(size: int) -> Image.Image:
    hi = size * 4
    img = Image.new("RGBA", (hi, hi), (0, 0, 0, 0))
    draw = ImageDraw.Draw(img)
    pad = int(hi * 0.04)
    draw.ellipse([pad, pad, hi - pad, hi - pad], fill=BG_COLOR)
    draw_centered_char(img, "倉", int(hi * 0.56))
    return img.resize((size, size), Image.Resampling.LANCZOS)


def render_adaptive_foreground(size: int) -> Image.Image:
    # Android adaptive icon safe zone is inner 66/108 (~61%)
    hi = size * 4
    img = Image.new("RGBA", (hi, hi), (0, 0, 0, 0))
    draw_centered_char(img, "倉", int(hi * 0.44))
    return img.resize((size, size), Image.Resampling.LANCZOS)


def main() -> None:
    # Legacy square & round launcher mipmap sizes (dp * scale: 48dp base)
    mipmap_sizes = {
        "mdpi": 48,
        "hdpi": 72,
        "xhdpi": 96,
        "xxhdpi": 144,
        "xxxhdpi": 192,
    }
    # Adaptive foreground layer sizes (108dp base)
    fg_sizes = {
        "mdpi": 108,
        "hdpi": 162,
        "xhdpi": 216,
        "xxhdpi": 324,
        "xxxhdpi": 432,
    }

    for density, px in mipmap_sizes.items():
        mdir = OUT_RES / f"mipmap-{density}"
        mdir.mkdir(parents=True, exist_ok=True)
        render_square_icon(px).save(mdir / "ic_launcher.png")
        render_round_icon(px).save(mdir / "ic_launcher_round.png")

    for density, px in fg_sizes.items():
        ddir = OUT_RES / f"drawable-{density}"
        ddir.mkdir(parents=True, exist_ok=True)
        render_adaptive_foreground(px).save(ddir / "ic_launcher_foreground.png")

    bg_dir = OUT_RES / "drawable"
    bg_dir.mkdir(parents=True, exist_ok=True)
    (bg_dir / "ic_launcher_background.xml").write_text(
        '<?xml version="1.0" encoding="utf-8"?>\n'
        '<vector xmlns:android="http://schemas.android.com/apk/res/android"\n'
        '    android:width="108dp"\n'
        '    android:height="108dp"\n'
        '    android:viewportWidth="108"\n'
        '    android:viewportHeight="108">\n'
        '    <path\n'
        '        android:fillColor="#2F5D8C"\n'
        '        android:pathData="M0,0h108v108h-108z" />\n'
        '</vector>\n',
        encoding="utf-8",
    )
    print(f"Generated Android icons in {OUT_RES}")


if __name__ == "__main__":
    main()
