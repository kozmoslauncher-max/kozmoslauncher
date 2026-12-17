import math
import os
import shutil
import subprocess
from PIL import Image, ImageDraw, ImageFilter

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ART_DIR = os.path.join(ROOT, "assets", "art")
UI_DIR = os.path.join(ROOT, "assets", "ui")
TEMP_DIR = os.path.join(ROOT, "obj", "official_raw")
SHEET_PATH = os.path.join(ROOT, "obj", "official_art_sheet.png")

TTPF = os.path.join(os.environ.get("GTA6_GAME_DIR", r"C:\Games\GTA6"), "data", "ttdb", "ui", "ttdb_ui.ttpf")
VICERPF = os.environ.get("VICERPF_EXE", os.path.join(ROOT, "tools", "vicerpf.exe"))

STATION_HASHES = {
    "african":                     ("radio_afrobank_fm",            "a9f0c7e3951a62e2"),
    "back_country_radio":          ("radio_back_country",           "e9165d5ef981d091"),
    "circoloco":                   ("radio_circoloco",              "1e309f2c63eeb493"),
    "club_joh_tracks":             ("audio_mix_joh_01",             "ec7a0bb0715e66c6"),
    "cocoteo_fm":                  ("radio_cocoteo_fm",             "1047634647d264e3"),
    "dirty_south_classics":        ("radio_dirty_south_classics",   "2e4eface3675392e"),
    "dj_mixes_giorgios_apartment": ("audio_mix_vyb_01",             "dbf19eaef93e96f9"),
    "emotion":                     ("radio_emotion",                "c17c29bfcf53a50c"),
    "podcast_final_act":           ("audio_podcast_final_act",      "28b7cf0abddb39d1"),
    "flash_fm":                    ("radio_flash_fm",               "3deba55f48dff63c"),
    "podcast_fmm":                 ("audio_podcast_fmm",            "42f49cf5ecb2d171"),
    "gloriana_blues_radio":        ("radio_gloriana_blues",         "2c53570927ddeffb"),
    "haitian_mixtape":             ("audio_mix_haitian",            "10a999ef905e45be"),
    "honey_fm":                    ("radio_honey_fm",               "fd6bf09db2eff2d0"),
    "kaleidoscope_fm":             ("radio_kaleidoscope",           "de373e51e225568f"),
    "leonida_jazz_radio":          ("radio_leonida_jazz",           "ba05ab4c4eeb3867"),
    "radio_on_u":                  ("radio_on_u",                   "c5f0175e7adb39d0"),
    "radio_la_ola":                ("radio_la_ola",                 "126e65a7c5022869"),
    "rusty_anchor_jukebox":        ("audio_mix_the_vault",          "718dc4e912037335"),
    "stockyard_fm":                ("radio_stockyard_fm",           "105acb2a26a0e144"),
    "symphony_fm":                 ("radio_symphony_fm",            "998ce7caf79b6b77"),
    "the_chamber":                 ("radio_the_chamber",            "a5832a72153db6a1"),
    "podcast_safetrap":            ("audio_podcast_the_safe_trap",  "9356b9f36943ed24"),
    "v_rock":                      ("radio_v_rock",                 "0becec32ec868791"),
    "vcrr":                        ("radio_vcrr",                   "d7e05effc431294a"),
    "vice_city_fm":                ("radio_vice_city_fm",           "c176ec7c3d4760fc"),
    "wwfm":                        ("radio_worldwide_fm",           "4359c7f4810a61c7"),
}


def find_extracted_png(base_dir: str, h: str):
    for root, _, files in os.walk(base_dir):
        for fn in files:
            if fn.lower() == f"{h.lower()}.png":
                return os.path.join(root, fn)
    return None


def sample_backdrop_color(im: Image.Image):
    small = im.resize((32, 32), Image.Resampling.BILINEAR)
    px = list(small.getdata())
    # Average visible non-near-black / non-near-white hues for rich dark radial backdrop
    r_sum = g_sum = b_sum = w_sum = 0.0
    for r, g, b, a in px:
        if a < 64:
            continue
        sat = max(r, g, b) - min(r, g, b)
        w = 1.0 + sat / 32.0
        r_sum += r * w
        g_sum += g * w
        b_sum += b * w
        w_sum += w
    if w_sum <= 0:
        return (26, 30, 38)
    ar = int(max(18, min(68, (r_sum / w_sum) * 0.28)))
    ag = int(max(20, min(68, (g_sum / w_sum) * 0.28)))
    ab = int(max(24, min(78, (b_sum / w_sum) * 0.30)))
    return (ar, ag, ab)


def format_cover_art(src_png: str, dst_png: str, size: int = 256):
    src = Image.open(src_png).convert("RGBA")
    w, h = src.size

    # Check transparency ratio
    alpha_vals = list(src.getchannel("A").getdata())
    trans_ratio = sum(1 for a in alpha_vals if a < 220) / float(max(1, len(alpha_vals)))

    if trans_ratio > 0.08:
        # Transparent badge/logo -> composite centered onto a sleek dark radial tile
        cr, cg, cb = sample_backdrop_color(src)
        tile = Image.new("RGBA", (size, size), (14, 16, 20, 255))
        glow = Image.new("RGBA", (size, size), (0, 0, 0, 0))
        gd = ImageDraw.Draw(glow)
        gd.ellipse((size * 0.08, size * 0.08, size * 0.92, size * 0.92),
                   fill=(min(255, cr * 2 + 12), min(255, cg * 2 + 12), min(255, cb * 2 + 16), 210))
        glow = glow.filter(ImageFilter.GaussianBlur(size * 0.14))
        tile = Image.alpha_composite(tile, glow)

        # Fit badge inside 86% box preserving aspect ratio
        max_dim = int(size * 0.86)
        scale = min(max_dim / float(max(1, w)), max_dim / float(max(1, h)))
        nw = max(1, int(round(w * scale)))
        nh = max(1, int(round(h * scale)))
        fg = src.resize((nw, nh), Image.Resampling.LANCZOS)
        ox = (size - nw) // 2
        oy = (size - nh) // 2
        tile.alpha_composite(fg, (ox, oy))
        out = tile
    else:
        # Full-bleed cover art -> center-crop/fit square and resize smoothly
        if w != h:
            side = min(w, h)
            left = (w - side) // 2
            top = (h - side) // 2
            src = src.crop((left, top, left + side, top + side))
        out = src.resize((size, size), Image.Resampling.LANCZOS)

    # Crisp 16px rounded corners
    mask = Image.new("L", (size, size), 0)
    ImageDraw.Draw(mask).rounded_rectangle((0, 0, size - 1, size - 1), radius=16, fill=255)
    out.putalpha(mask)
    out.save(dst_png, "PNG")


def draw_phone_app_icon(path: str, focus_ring: bool, size: int = 256):
    # Matches GTA VI held 3D phone icon grid: soft dark drop shadow, circular icon,
    # slight glossy highlight, crisp tilted white/dark waves, optional white focus ring.
    S = size * 4
    img = Image.new("RGBA", (S, S), (0, 0, 0, 0))
    cx, cy = S / 2.0, S / 2.0
    r = S * 0.395

    # Soft drop shadow underneath
    sh = Image.new("RGBA", (S, S), (0, 0, 0, 0))
    shd = ImageDraw.Draw(sh)
    shd.ellipse((cx - r * 1.02, cy - r * 0.94 + S * 0.025, cx + r * 1.02, cy + r * 1.06 + S * 0.025),
                fill=(0, 0, 0, 145))
    sh = sh.filter(ImageFilter.GaussianBlur(S * 0.032))
    img = Image.alpha_composite(img, sh)

    d = ImageDraw.Draw(img)
    # Outer bezel ring
    if focus_ring:
        d.ellipse((cx - r * 1.12, cy - r * 1.12, cx + r * 1.12, cy + r * 1.12),
                  outline=(255, 255, 255, 245), width=max(6, int(S * 0.032)))

    # Spotify emerald base circle + subtle dark rim
    d.ellipse((cx - r, cy - r, cx + r, cy + r), fill=(26, 178, 80, 255))

    # Top-left phone glass sheen clipped to circle
    gloss = Image.new("RGBA", (S, S), (0, 0, 0, 0))
    gd = ImageDraw.Draw(gloss)
    gd.ellipse((cx - r * 0.92, cy - r * 1.02, cx + r * 0.80, cy + r * 0.30), fill=(120, 248, 165, 72))
    mask = Image.new("L", (S, S), 0)
    ImageDraw.Draw(mask).ellipse((cx - r, cy - r, cx + r, cy + r), fill=255)
    img = Image.alpha_composite(img, Image.composite(gloss, Image.new("RGBA", (S, S), (0, 0, 0, 0)), mask))

    # Crisp white Spotify arcs tilted slightly like GTA VI phone screen perspective
    wave = Image.new("RGBA", (S, S), (0, 0, 0, 0))
    wd = ImageDraw.Draw(wave)
    bars = [
        (-0.17, 0.56, 0.135, -50, 50),
        (-0.01, 0.47, 0.115, -48, 48),
        (0.14, 0.38, 0.095, -45, 45),
    ]
    ink = (248, 252, 249, 255)
    for y_off_f, arc_r_f, thick_f, a0, a1 in bars:
        ar = r * arc_r_f * 1.45
        ay_center = cy + r * (y_off_f + 0.58)
        thick = max(4, int(r * thick_f))
        pts = []
        steps = 40
        for i in range(steps + 1):
            t = i / steps
            ang = math.radians(-90 + a0 + (a1 - a0) * t)
            pts.append((cx + ar * math.cos(ang), ay_center + ar * math.sin(ang)))
        wd.line(pts, fill=ink, width=thick, joint="curve")
        for ex, ey in (pts[0], pts[-1]):
            er = thick / 2.0
            wd.ellipse((ex - er, ey - er, ex + er, ey + er), fill=ink)

    # Rotate subtly (+7 deg perspective match)
    wave = wave.rotate(-7.5, resample=Image.Resampling.BICUBIC, center=(cx, cy))
    img = Image.alpha_composite(img, wave)

    # Subtle slight vertical foreshortening (-4% width or subtle 7deg tilt matches held phone)
    img.resize((size, size), Image.Resampling.LANCZOS).save(path, "PNG")


def build_contact_sheet():
    keys = sorted(STATION_HASHES.keys())
    cols = 6
    rows = math.ceil((len(keys) + 2) / cols)
    cell = 180
    sheet = Image.new("RGBA", (cols * cell, rows * cell), (16, 18, 22, 255))
    d = ImageDraw.Draw(sheet)
    idx = 0
    for k in keys:
        r, c = divmod(idx, cols)
        p = os.path.join(ART_DIR, f"{k}.png")
        im = Image.open(p).convert("RGBA").resize((140, 140), Image.Resampling.LANCZOS)
        sheet.alpha_composite(im, (c * cell + 20, r * cell + 10))
        d.text((c * cell + 90, r * cell + 158), k[:20], fill=(220, 225, 235, 255), anchor="mt")
        idx += 1
    for fn, label in [("spotify_phone_app.png", "phone_app"), ("spotify_phone_app_focus.png", "phone_focus")]:
        r, c = divmod(idx, cols)
        im = Image.open(os.path.join(UI_DIR, fn)).convert("RGBA").resize((140, 140), Image.Resampling.LANCZOS)
        sheet.alpha_composite(im, (c * cell + 20, r * cell + 10))
        d.text((c * cell + 90, r * cell + 158), label, fill=(30, 215, 96, 255), anchor="mt")
        idx += 1
    sheet.save(SHEET_PATH, "PNG")


def main():
    if os.path.exists(TEMP_DIR):
        shutil.rmtree(TEMP_DIR)
    os.makedirs(TEMP_DIR, exist_ok=True)
    os.makedirs(ART_DIR, exist_ok=True)
    os.makedirs(UI_DIR, exist_ok=True)

    ok = 0
    for sid, (tid, h) in STATION_HASHES.items():
        sub = os.path.join(TEMP_DIR, sid)
        os.makedirs(sub, exist_ok=True)
        cmd = [VICERPF, "convert", "-o", sub, f"{TTPF}/{h}"]
        res = subprocess.run(cmd, capture_output=True, text=True)
        png = find_extracted_png(sub, h)
        if not png or not os.path.exists(png):
            raise RuntimeError(f"Failed to extract {sid} ({tid} / {h}): {res.stdout} {res.stderr}")
        dst = os.path.join(ART_DIR, f"{sid}.png")
        format_cover_art(png, dst, 256)
        ok += 1
        print(f"[{ok:02d}/27] {sid:30s} <- {tid} ({os.path.getsize(dst)} B)")

    draw_phone_app_icon(os.path.join(UI_DIR, "spotify_phone_app.png"), False, 256)
    draw_phone_app_icon(os.path.join(UI_DIR, "spotify_phone_app_focus.png"), True, 256)
    build_contact_sheet()
    shutil.rmtree(TEMP_DIR, ignore_errors=True)
    print(f"DONE: {ok} official covers + 2 phone icons + sheet at {SHEET_PATH}")


if __name__ == "__main__":
    main()
