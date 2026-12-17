"""Kozmos Muzik arayuz gorselleri: Kozmos renkleri (pembe #FF3CAC, camgobegi #00F5D4).

build_assets.py'deki cizim fonksiyonlarini kullanir; logo tamamen Kozmos'a ozgu bir
nota rozetidir. Kullanim: python kozmos_assets.py <cikis_klasoru>
"""
import math
import os
import sys

from PIL import Image, ImageDraw, ImageFilter, ImageFont

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import build_assets as ba  # noqa: E402

PINK = (255, 60, 172, 255)
VIOLET = (123, 47, 247, 255)
CYAN = (0, 245, 212, 255)
FONT_BOLD = "/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf"


def load_font(size: int, bold: bool = True):
    for p in (r"C:\Windows\Fonts\segoeuib.ttf", FONT_BOLD):
        if os.path.exists(p):
            return ImageFont.truetype(p, size)
    return ImageFont.load_default()


ba.load_font = load_font


def star_points(cx, cy, r_out, r_in, n=5, rot=-90.0):
    pts = []
    for i in range(n * 2):
        r = r_out if i % 2 == 0 else r_in
        a = math.radians(rot + i * 180.0 / n)
        pts.append((cx + r * math.cos(a), cy + r * math.sin(a)))
    return pts


def draw_kozmos_music_icon(path: str, size: int = 256, glow: bool = False):
    S = size * 4
    img = Image.new("RGBA", (S, S), (0, 0, 0, 0))
    cx = cy = S / 2.0
    r = S * (0.40 if glow else 0.46)

    if glow:
        halo = Image.new("RGBA", (S, S), (0, 0, 0, 0))
        ImageDraw.Draw(halo).ellipse((cx - r * 1.18, cy - r * 1.18, cx + r * 1.18, cy + r * 1.18), fill=(255, 60, 172, 150))
        img = Image.alpha_composite(img, halo.filter(ImageFilter.GaussianBlur(S * 0.06)))

    # Pembe -> mor capraz gecisli daire
    grad = Image.new("RGBA", (S, S))
    gp = grad.load()
    for y in range(S):
        for x in range(0, S):
            t = min(1.0, max(0.0, (x + y) / (2.0 * S)))
            gp[x, y] = tuple(int(PINK[i] * (1 - t) + VIOLET[i] * t) for i in range(3)) + (255,)
    mask = Image.new("L", (S, S), 0)
    ImageDraw.Draw(mask).ellipse((cx - r, cy - r, cx + r, cy + r), fill=255)
    img = Image.alpha_composite(img, Image.composite(grad, Image.new("RGBA", (S, S), (0, 0, 0, 0)), mask))

    # Ince ic halka (ayri katmanda, saydamligi dogru karissin)
    ring = Image.new("RGBA", (S, S), (0, 0, 0, 0))
    ImageDraw.Draw(ring).ellipse((cx - r * 0.86, cy - r * 0.86, cx + r * 0.86, cy + r * 0.86),
                                 outline=(255, 255, 255, 70), width=max(2, int(r * 0.03)))
    img = Image.alpha_composite(img, ring)
    d = ImageDraw.Draw(img)

    # Beyaz cift nota: iki bas, iki sap, egik kiris
    white = (255, 255, 255, 255)
    hw, hh = r * 0.19, r * 0.14
    hx1, hy1 = cx - r * 0.30, cy + r * 0.32
    hx2, hy2 = cx + r * 0.24, cy + r * 0.22
    for hx, hy in ((hx1, hy1), (hx2, hy2)):
        d.ellipse((hx - hw, hy - hh, hx + hw, hy + hh), fill=white)
    sw = max(3, int(r * 0.075))
    s1x, s2x = hx1 + hw - sw / 2, hx2 + hw - sw / 2
    top1, top2 = cy - r * 0.40, cy - r * 0.50
    d.rectangle((s1x - sw / 2, top1, s1x + sw / 2, hy1), fill=white)
    d.rectangle((s2x - sw / 2, top2, s2x + sw / 2, hy2), fill=white)
    bt = r * 0.15
    d.polygon([(s1x - sw / 2, top1), (s2x + sw / 2, top2), (s2x + sw / 2, top2 + bt), (s1x - sw / 2, top1 + bt)], fill=white)

    # Kozmos yildizi (camgobegi), sag ustte
    d.polygon(star_points(cx + r * 0.58, cy - r * 0.55, r * 0.20, r * 0.085), fill=CYAN)

    img.resize((size, size), Image.Resampling.LANCZOS).save(path, "PNG")


def main(out_root: str):
    ui = os.path.join(out_root, "ui")
    art = os.path.join(out_root, "art")
    os.makedirs(ui, exist_ok=True)
    os.makedirs(art, exist_ok=True)

    draw_kozmos_music_icon(os.path.join(ui, "kozmos_muzik.png"), 256, glow=False)
    draw_kozmos_music_icon(os.path.join(ui, "kozmos_muzik_glow.png"), 256, glow=True)

    ba.draw_rounded_box(os.path.join(ui, "panel_bg.png"), 512, 512, 22, (18, 14, 28, 242), (60, 40, 80, 210), 2)
    ba.draw_rounded_box(os.path.join(ui, "card_bg.png"), 256, 256, 16, (28, 22, 40, 242), (52, 44, 70, 160), 1)
    ba.draw_rounded_box(os.path.join(ui, "card_hover.png"), 256, 256, 16, (42, 34, 56, 248), (255, 60, 172, 190), 2)
    # Dosya adi kodda boyle kaldi; rengi Kozmos pembesi
    ba.draw_rounded_box(os.path.join(ui, "pill_green.png"), 256, 96, 48, PINK)
    ba.draw_rounded_box(os.path.join(ui, "pill_dark.png"), 256, 96, 48, (34, 28, 46, 235), (90, 76, 110, 180), 2)

    WHT = (245, 247, 250, 255)
    DIM = (178, 174, 200, 255)
    DRK = (16, 10, 24, 255)
    RED = (240, 90, 100, 255)
    icons = [
        ("ic_play.png", "play", DRK), ("ic_play_w.png", "play", WHT), ("ic_pause.png", "pause", DRK),
        ("ic_prev.png", "prev", WHT), ("ic_next.png", "next", WHT), ("ic_back10.png", "back10", DIM),
        ("ic_fwd10.png", "fwd10", DIM), ("ic_shuffle.png", "shuffle", DIM), ("ic_shuffle_on.png", "shuffle", PINK),
        ("ic_repeat.png", "repeat", DIM), ("ic_repeat_on.png", "repeat", PINK), ("ic_repeat_one.png", "repeat1", PINK),
        ("ic_heart.png", "heart_outline", DIM), ("ic_heart_on.png", "heart_fill", PINK), ("ic_plus.png", "plus", WHT),
        ("ic_trash.png", "trash", RED), ("ic_search.png", "search", DIM), ("ic_home.png", "home", WHT),
        ("ic_album.png", "album", WHT), ("ic_artist.png", "artist", WHT), ("ic_music.png", "music", WHT),
        ("ic_playlist.png", "playlist", WHT), ("ic_car.png", "car", CYAN), ("ic_headphones.png", "headphones", CYAN),
        ("ic_headphones_off.png", "headphones_off", (255, 184, 77, 255)), ("ic_vol_high.png", "vol_high", DIM),
        ("ic_vol_mute.png", "vol_mute", RED), ("ic_cursor.png", "cursor", WHT),
    ]
    for fname, kind, col in icons:
        ba.draw_icon(os.path.join(ui, fname), kind, col, 128)

    ba.PALETTES["art_favorites"] = ("#7C3AED", "#FF3CAC", "\u2665", "FAVOR\u0130LER")
    ba.PALETTES["art_playlist"] = ("#FF3CAC", "#2A0F3A", "\u266b", "\u00c7ALMA L\u0130STES\u0130")
    for sid in ("art_favorites", "art_playlist", "art_custom"):
        ba.draw_album_art(os.path.join(art, f"{sid}.png"), sid)


if __name__ == "__main__":
    main(sys.argv[1] if len(sys.argv) > 1 else "out")
