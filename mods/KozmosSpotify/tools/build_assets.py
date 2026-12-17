import csv
import math
import os
from PIL import Image, ImageDraw, ImageFilter, ImageFont

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ASSETS_DIR = os.path.join(ROOT, "assets")
UI_DIR = os.path.join(ASSETS_DIR, "ui")
ART_DIR = os.path.join(ASSETS_DIR, "art")
CATALOG_TSV = os.path.join(ASSETS_DIR, "catalog.tsv")


def load_font(size: int, bold: bool = True):
    candidates = [
        r"C:\Windows\Fonts\segoeuib.ttf" if bold else r"C:\Windows\Fonts\segoeui.ttf",
        r"C:\Windows\Fonts\arialbd.ttf" if bold else r"C:\Windows\Fonts\arial.ttf",
    ]
    for p in candidates:
        if os.path.exists(p):
            try:
                return ImageFont.truetype(p, size)
            except Exception:
                pass
    return ImageFont.load_default()


def hex_rgb(h: str):
    h = h.lstrip("#")
    return tuple(int(h[i:i+2], 16) for i in (0, 2, 4))


def draw_spotify_logo(path: str, size: int = 256, glow: bool = False):
    S = size * 4
    img = Image.new("RGBA", (S, S), (0, 0, 0, 0))
    d = ImageDraw.Draw(img)
    cx, cy = S / 2.0, S / 2.0
    r = S * (0.42 if glow else 0.46)

    if glow:
        halo = Image.new("RGBA", (S, S), (0, 0, 0, 0))
        hd = ImageDraw.Draw(halo)
        hd.ellipse((cx - r * 1.14, cy - r * 1.14, cx + r * 1.14, cy + r * 1.14), fill=(29, 185, 84, 150))
        halo = halo.filter(ImageFilter.GaussianBlur(S * 0.055))
        img = Image.alpha_composite(img, halo)
        d = ImageDraw.Draw(img)

    # Outer rim sheen + core circle
    d.ellipse((cx - r, cy - r, cx + r, cy + r), fill=(29, 185, 84, 255))
    # Subtle top-left gloss arc
    gloss = Image.new("RGBA", (S, S), (0, 0, 0, 0))
    gd = ImageDraw.Draw(gloss)
    gd.ellipse((cx - r * 0.88, cy - r * 0.94, cx + r * 0.65, cy + r * 0.45), fill=(95, 232, 140, 48))
    mask = Image.new("L", (S, S), 0)
    ImageDraw.Draw(mask).ellipse((cx - r, cy - r, cx + r, cy + r), fill=255)
    img = Image.alpha_composite(img, Image.composite(gloss, Image.new("RGBA", (S, S), (0, 0, 0, 0)), mask))

    # Three crisp curved dark bars tilted slightly like the real Spotify badge
    wave = Image.new("RGBA", (S, S), (0, 0, 0, 0))
    wd = ImageDraw.Draw(wave)
    bars = [
        (-0.17, 0.56, 0.135, 28, -50, 50),
        (-0.01, 0.47, 0.115, 25, -48, 48),
        (0.14, 0.38, 0.095, 22, -45, 45),
    ]
    dark = (14, 17, 15, 255)
    for y_off_f, arc_r_f, thick_f, deg, a0, a1 in bars:
        ar = r * arc_r_f * 1.45
        ay_center = cy + r * (y_off_f + 0.58)
        thick = max(4, int(r * thick_f))
        pts = []
        steps = 40
        for i in range(steps + 1):
            t = i / steps
            ang = math.radians(-90 + a0 + (a1 - a0) * t)
            px = cx + ar * math.cos(ang)
            py = ay_center + ar * math.sin(ang)
            pts.append((px, py))
        wd.line(pts, fill=dark, width=thick, joint="curve")
        for end_pt in (pts[0], pts[-1]):
            er = thick / 2.0
            wd.ellipse((end_pt[0] - er, end_pt[1] - er, end_pt[0] + er, end_pt[1] + er), fill=dark)

    wave = wave.rotate(-8, resample=Image.Resampling.BICUBIC, center=(cx, cy))
    img = Image.alpha_composite(img, wave)
    img.resize((size, size), Image.Resampling.LANCZOS).save(path, "PNG")


def draw_rounded_box(path: str, w: int, h: int, r: int, fill_rgba, border_rgba=None, border_px: int = 2):
    S = 2
    img = Image.new("RGBA", (w * S, h * S), (0, 0, 0, 0))
    d = ImageDraw.Draw(img)
    d.rounded_rectangle((0, 0, w * S - 1, h * S - 1), radius=r * S, fill=fill_rgba,
                        outline=border_rgba, width=border_px * S if border_rgba else 0)
    img.resize((w, h), Image.Resampling.LANCZOS).save(path, "PNG")


def draw_icon(path: str, kind: str, color=(255, 255, 255, 255), size: int = 128):
    S = size * 4
    img = Image.new("RGBA", (S, S), (0, 0, 0, 0))
    d = ImageDraw.Draw(img)
    c = color
    u = S / 100.0

    def p(x, y):
        return (x * u, y * u)

    def cap_line(pts, w):
        d.line([p(x, y) for x, y in pts], fill=c, width=max(2, int(w * u)), joint="curve")
        rad = w * u / 2.0
        for x, y in (pts[0], pts[-1]):
            d.ellipse((x * u - rad, y * u - rad, x * u + rad, y * u + rad), fill=c)

    if kind == "play":
        d.polygon([p(30, 20), p(80, 50), p(30, 80)], fill=c)
    elif kind == "pause":
        d.rounded_rectangle([p(27, 22), p(43, 78)], radius=3 * u, fill=c)
        d.rounded_rectangle([p(57, 22), p(73, 78)], radius=3 * u, fill=c)
    elif kind == "next":
        d.polygon([p(22, 24), p(62, 50), p(22, 76)], fill=c)
        d.rounded_rectangle([p(66, 24), p(78, 76)], radius=3 * u, fill=c)
    elif kind == "prev":
        d.rounded_rectangle([p(22, 24), p(34, 76)], radius=3 * u, fill=c)
        d.polygon([p(78, 24), p(38, 50), p(78, 76)], fill=c)
    elif kind == "back10":
        d.arc([p(22, 24), p(78, 80)], start=-60, end=230, fill=c, width=int(8 * u))
        d.polygon([p(32, 16), p(18, 30), p(36, 36)], fill=c)
        fnt = load_font(int(25 * u), True)
        d.text(p(50, 53), "10", fill=c, font=fnt, anchor="mm")
    elif kind == "fwd10":
        d.arc([p(22, 24), p(78, 80)], start=-50, end=240, fill=c, width=int(8 * u))
        d.polygon([p(68, 16), p(82, 30), p(64, 36)], fill=c)
        fnt = load_font(int(25 * u), True)
        d.text(p(50, 53), "10", fill=c, font=fnt, anchor="mm")
    elif kind == "shuffle":
        cap_line([(18, 32), (38, 32), (62, 68), (80, 68)], 7.5)
        cap_line([(18, 68), (38, 68), (62, 32), (80, 32)], 7.5)
        d.polygon([p(72, 22), p(88, 32), p(72, 42)], fill=c)
        d.polygon([p(72, 58), p(88, 68), p(72, 78)], fill=c)
    elif kind == "repeat" or kind == "repeat1":
        cap_line([(22, 46), (22, 30), (74, 30)], 7.5)
        cap_line([(78, 54), (78, 70), (26, 70)], 7.5)
        d.polygon([p(68, 20), p(86, 30), p(68, 40)], fill=c)
        d.polygon([p(32, 60), p(14, 70), p(32, 80)], fill=c)
        if kind == "repeat1":
            fnt = load_font(int(26 * u), True)
            d.text(p(50, 50), "1", fill=c, font=fnt, anchor="mm")
    elif kind == "heart_outline" or kind == "heart_fill":
        pts = []
        for i in range(90):
            t = 2 * math.pi * i / 90.0
            hx = 16 * (math.sin(t) ** 3)
            hy = -(13 * math.cos(t) - 5 * math.cos(2 * t) - 2 * math.cos(3 * t) - math.cos(4 * t))
            pts.append(p(50 + hx * 2.1, 49 + hy * 2.1))
        if kind == "heart_fill":
            d.polygon(pts, fill=c)
        else:
            d.line(pts + [pts[0]], fill=c, width=int(7.5 * u), joint="curve")
    elif kind == "plus":
        cap_line([(50, 24), (50, 76)], 9)
        cap_line([(24, 50), (76, 50)], 9)
    elif kind == "trash":
        cap_line([(24, 30), (76, 30)], 7)
        cap_line([(40, 20), (60, 20)], 7)
        d.rounded_rectangle([p(30, 34), p(70, 82)], radius=5 * u, outline=c, width=int(6.5 * u))
        cap_line([(43, 46), (43, 68)], 5.5)
        cap_line([(57, 46), (57, 68)], 5.5)
    elif kind == "search":
        d.ellipse([p(20, 20), p(66, 66)], outline=c, width=int(8 * u))
        cap_line([(60, 60), (82, 82)], 9)
    elif kind == "home":
        d.polygon([p(16, 48), p(50, 18), p(84, 48), p(76, 48), p(76, 82), p(58, 82), p(58, 58), p(42, 58), p(42, 82), p(24, 82), p(24, 48)], fill=c)
    elif kind == "album":
        d.ellipse([p(18, 18), p(82, 82)], outline=c, width=int(7 * u))
        d.ellipse([p(42, 42), p(58, 58)], outline=c, width=int(6 * u))
    elif kind == "artist":
        d.ellipse([p(35, 18), p(65, 48)], fill=c)
        d.chord([p(20, 52), p(80, 95)], start=180, end=360, fill=c)
    elif kind == "music":
        d.ellipse([p(22, 62), p(42, 80)], fill=c)
        d.ellipse([p(58, 56), p(78, 74)], fill=c)
        cap_line([(40, 69), (40, 26), (76, 20), (76, 63)], 7)
        cap_line([(40, 37), (76, 31)], 7)
    elif kind == "playlist":
        cap_line([(20, 28), (64, 28)], 7)
        cap_line([(20, 48), (64, 48)], 7)
        cap_line([(20, 68), (48, 68)], 7)
        d.ellipse([p(56, 60), p(76, 78)], fill=c)
        cap_line([(74, 67), (74, 34), (86, 38)], 6.5)
    elif kind == "car":
        d.polygon([p(22, 48), p(32, 28), p(68, 28), p(78, 48)], fill=c)
        d.rounded_rectangle([p(16, 46), p(84, 70)], radius=6 * u, fill=c)
        d.rounded_rectangle([p(22, 70), p(34, 80)], radius=3 * u, fill=c)
        d.rounded_rectangle([p(66, 70), p(78, 80)], radius=3 * u, fill=c)
        d.ellipse([p(22, 52), p(33, 63)], fill=(18, 18, 18, 255))
        d.ellipse([p(67, 52), p(78, 63)], fill=(18, 18, 18, 255))
    elif kind == "headphones" or kind == "headphones_off":
        d.arc([p(20, 20), p(80, 78)], start=180, end=360, fill=c, width=int(8 * u))
        d.rounded_rectangle([p(16, 48), p(32, 78)], radius=6 * u, fill=c)
        d.rounded_rectangle([p(68, 48), p(84, 78)], radius=6 * u, fill=c)
        if kind == "headphones_off":
            cap_line([(16, 84), (84, 16)], 8)
    elif kind == "vol_high" or kind == "vol_mute":
        d.polygon([p(18, 40), p(34, 40), p(52, 24), p(52, 76), p(34, 60), p(18, 60)], fill=c)
        if kind == "vol_high":
            d.arc([p(50, 32), p(70, 68)], start=-55, end=55, fill=c, width=int(6.5 * u))
            d.arc([p(56, 20), p(84, 80)], start=-55, end=55, fill=c, width=int(6.5 * u))
        else:
            cap_line([(62, 38), (82, 62)], 7.5)
            cap_line([(82, 38), (62, 62)], 7.5)
    elif kind == "cursor":
        d.polygon([p(16, 12), p(16, 82), p(34, 64), p(48, 88), p(59, 82), p(45, 58), p(70, 56)],
                  fill=(255, 255, 255, 255), outline=(12, 14, 16, 255), width=max(2, int(4 * u)))

    img.resize((size, size), Image.Resampling.LANCZOS).save(path, "PNG")


PALETTES = {
    "flash_fm": ("#FF2E93", "#6A00F4", "FM", "FLASH FM"),
    "v_rock": ("#D90429", "#1A0509", "VR", "V-ROCK"),
    "emotion": ("#FF5E7E", "#4A154B", "98.3", "EMOTION"),
    "vice_city_fm": ("#00E5FF", "#FF2A85", "VC", "VICE CITY FM"),
    "vcrr": ("#FF8C00", "#3B0A45", "VCRR", "VCRR"),
    "honey_fm": ("#FFB703", "#582F0E", "HF", "HONEY FM"),
    "dirty_south_classics": ("#7209B7", "#140826", "DSC", "DIRTY SOUTH"),
    "the_chamber": ("#3A86FF", "#0A1128", "TC", "THE CHAMBER"),
    "cocoteo_fm": ("#06D6A0", "#073B4C", "CO", "COCOTEO FM"),
    "radio_la_ola": ("#FF6B35", "#004E89", "OLA", "LA OLA"),
    "back_country_radio": ("#BC6C25", "#283618", "BCR", "BACK COUNTRY"),
    "gloriana_blues_radio": ("#457B9D", "#1D3557", "GB", "GLORIANA"),
    "leonida_jazz_radio": ("#E09F3E", "#331E36", "JAZZ", "LEONIDA JAZZ"),
    "symphony_fm": ("#CDB4DB", "#231942", "SYM", "SYMPHONY"),
    "stockyard_fm": ("#E63946", "#2B2D42", "SYF", "STOCKYARD"),
    "kaleidoscope_fm": ("#8338EC", "#00BBF9", "KAL", "KALEIDOSCOPE"),
    "circoloco": ("#EF233C", "#2B2D42", "CL", "CIRCOLOCO"),
    "wwfm": ("#2EC4B6", "#011627", "WW", "WORLDWIDE"),
    "radio_on_u": ("#52B788", "#081C15", "ONU", "ON-U SOUND"),
    "african": ("#F77F00", "#2A9D8F", "AF", "AFROBEATS"),
    "haitian_mixtape": ("#0077B6", "#D62828", "HM", "HAITIAN MIX"),
    "club_joh_tracks": ("#F72585", "#1B0736", "CLB", "CLUB NIGHTS"),
    "dj_mixes_giorgios_apartment": ("#4CC9F0", "#240046", "MIX", "DJ MIXES"),
    "rusty_anchor_jukebox": ("#E76F51", "#264653", "JUK", "RUSTY ANCHOR"),
    "podcast_final_act": ("#9B2226", "#0A0908", "POD", "FINAL ACT"),
    "podcast_fmm": ("#5E60CE", "#161A1D", "POD", "FMM PODCAST"),
    "podcast_safetrap": ("#2A9D8F", "#1B1B1E", "POD", "SAFE TRAP"),
    "art_favorites": ("#7C3AED", "#1DB954", "♥", "FAVORİLER"),
    "art_playlist": ("#1DB954", "#0D2B22", "♫", "ÇALMA LİSTESİ"),
    "art_custom": ("#FB5607", "#3A0CA3", "MP3", "ÖZEL MÜZİK"),
}


def draw_album_art(path: str, station_id: str, title_label: str = ""):
    W, H = 256, 256
    S = 512
    c1_hex, c2_hex, badge, label = PALETTES.get(
        station_id, ("#1DB954", "#121212", station_id[:3].upper(), title_label.upper()[:14])
    )
    c1 = hex_rgb(c1_hex)
    c2 = hex_rgb(c2_hex)
    img = Image.new("RGBA", (S, S), (0, 0, 0, 255))
    px = img.load()
    for y in range(S):
        ty = y / float(S - 1)
        for x in range(S):
            tx = x / float(S - 1)
            t = 0.65 * ty + 0.35 * tx
            r = int(c1[0] * (1.0 - t) + c2[0] * t)
            g = int(c1[1] * (1.0 - t) + c2[1] * t)
            b = int(c1[2] * (1.0 - t) + c2[2] * t)
            px[x, y] = (r, g, b, 255)

    # Anti-aliased vinyl rings + bottom dark gradient overlay
    ov = Image.new("RGBA", (S, S), (0, 0, 0, 0))
    od = ImageDraw.Draw(ov)
    od.ellipse((-90, -90, 440, 440), outline=(255, 255, 255, 36), width=5)
    od.ellipse((220, 220, 640, 640), outline=(255, 255, 255, 28), width=6)
    od.polygon([(0, 355), (S, 260), (S, S), (0, S)], fill=(8, 10, 14, 155))
    img = Image.alpha_composite(img, ov)

    d = ImageDraw.Draw(img)
    if station_id == "art_favorites":
        pts = []
        for i in range(90):
            t = 2 * math.pi * i / 90.0
            hx = 16 * (math.sin(t) ** 3)
            hy = -(13 * math.cos(t) - 5 * math.cos(2 * t) - 2 * math.cos(3 * t) - math.cos(4 * t))
            pts.append((256 + hx * 5.2, 200 + hy * 5.2))
        d.polygon(pts, fill=(255, 255, 255, 240))
    else:
        f_big = load_font(112 if len(badge) <= 3 else 82, True)
        d.text((256, 206), badge, fill=(255, 255, 255, 245), font=f_big, anchor="mm")

    f_small = load_font(38 if len(label) <= 13 else 32, True)
    d.text((256, 428), label, fill=(255, 255, 255, 242), font=f_small, anchor="mm")
    d.rounded_rectangle((28, 28, 104, 36), radius=4, fill=(255, 255, 255, 200))

    mask = Image.new("L", (S, S), 0)
    ImageDraw.Draw(mask).rounded_rectangle((0, 0, S - 1, S - 1), radius=36, fill=255)
    img.putalpha(mask)
    img.resize((W, H), Image.Resampling.LANCZOS).save(path, "PNG")


def main():
    os.makedirs(UI_DIR, exist_ok=True)
    os.makedirs(ART_DIR, exist_ok=True)

    draw_spotify_logo(os.path.join(UI_DIR, "spotify_logo.png"), 256, glow=False)
    draw_spotify_logo(os.path.join(UI_DIR, "spotify_logo_glow.png"), 256, glow=True)

    draw_rounded_box(os.path.join(UI_DIR, "panel_bg.png"), 512, 512, 22, (18, 18, 18, 242), (42, 46, 44, 210), 2)
    draw_rounded_box(os.path.join(UI_DIR, "card_bg.png"), 256, 256, 16, (28, 28, 30, 242), (48, 48, 52, 160), 1)
    draw_rounded_box(os.path.join(UI_DIR, "card_hover.png"), 256, 256, 16, (44, 46, 48, 248), (29, 185, 84, 190), 2)
    draw_rounded_box(os.path.join(UI_DIR, "pill_green.png"), 256, 96, 48, (29, 185, 84, 255))
    draw_rounded_box(os.path.join(UI_DIR, "pill_dark.png"), 256, 96, 48, (36, 38, 40, 235), (80, 84, 88, 180), 2)

    WHT = (245, 247, 250, 255)
    DIM = (178, 182, 190, 255)
    GRN = (29, 185, 84, 255)
    DRK = (14, 16, 15, 255)
    RED = (240, 90, 100, 255)

    icons = [
        ("ic_play.png", "play", DRK),
        ("ic_play_w.png", "play", WHT),
        ("ic_pause.png", "pause", DRK),
        ("ic_prev.png", "prev", WHT),
        ("ic_next.png", "next", WHT),
        ("ic_back10.png", "back10", DIM),
        ("ic_fwd10.png", "fwd10", DIM),
        ("ic_shuffle.png", "shuffle", DIM),
        ("ic_shuffle_on.png", "shuffle", GRN),
        ("ic_repeat.png", "repeat", DIM),
        ("ic_repeat_on.png", "repeat", GRN),
        ("ic_repeat_one.png", "repeat1", GRN),
        ("ic_heart.png", "heart_outline", DIM),
        ("ic_heart_on.png", "heart_fill", GRN),
        ("ic_plus.png", "plus", WHT),
        ("ic_trash.png", "trash", RED),
        ("ic_search.png", "search", DIM),
        ("ic_home.png", "home", WHT),
        ("ic_album.png", "album", WHT),
        ("ic_artist.png", "artist", WHT),
        ("ic_music.png", "music", WHT),
        ("ic_playlist.png", "playlist", WHT),
        ("ic_car.png", "car", GRN),
        ("ic_headphones.png", "headphones", GRN),
        ("ic_headphones_off.png", "headphones_off", (255, 184, 77, 255)),
        ("ic_vol_high.png", "vol_high", DIM),
        ("ic_vol_mute.png", "vol_mute", RED),
        ("ic_cursor.png", "cursor", WHT),
    ]
    for fname, kind, col in icons:
        draw_icon(os.path.join(UI_DIR, fname), kind, col, 128)

    stations = {}
    if os.path.exists(CATALOG_TSV):
        with open(CATALOG_TSV, encoding="utf-8") as f:
            reader = csv.DictReader(f, delimiter="\t")
            for row in reader:
                stations[row["station_id"]] = row["station_name"]
    for sid in list(PALETTES.keys()):
        if sid.startswith("art_"):
            draw_album_art(os.path.join(ART_DIR, f"{sid}.png"), sid)
        else:
            draw_album_art(os.path.join(ART_DIR, f"{sid}.png"), sid, stations.get(sid, sid))
    for sid, sname in stations.items():
        p = os.path.join(ART_DIR, f"{sid}.png")
        if not os.path.exists(p):
            draw_album_art(p, sid, sname)

    print(f"Generated {len(icons) + 7} UI assets and {len(os.listdir(ART_DIR))} cover art PNGs.")


if __name__ == "__main__":
    main()
