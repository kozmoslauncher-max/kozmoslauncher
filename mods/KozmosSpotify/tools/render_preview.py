import csv
import os
from PIL import Image, ImageDraw, ImageFont

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
UI_DIR = os.path.join(ROOT, "assets", "ui")
ART_DIR = os.path.join(ROOT, "assets", "art")
CATALOG = os.path.join(ROOT, "assets", "catalog.tsv")
OUT_IMG = os.path.join(ROOT, "obj", "ui_preview_1080p.png")

W, H = 1920, 1080


def load_font(sz, bold=False):
    p = r"C:\Windows\Fonts\segoeuib.ttf" if bold else r"C:\Windows\Fonts\segoeui.ttf"
    return ImageFont.truetype(p, max(10, int(sz)))


def main():
    os.makedirs(os.path.dirname(OUT_IMG), exist_ok=True)
    # Dark Vice Sunset backdrop + dim
    canvas = Image.new("RGBA", (W, H), (22, 14, 30, 255))
    d = ImageDraw.Draw(canvas, "RGBA")
    d.rectangle((0, 0, W, H), fill=(5, 7, 9, 158))

    def paste_rel(path, x, y, w, h):
        if not os.path.exists(path):
            return
        im = Image.open(path).convert("RGBA").resize((max(1, int(w * W)), max(1, int(h * H))), Image.Resampling.LANCZOS)
        canvas.alpha_composite(im, (int(x * W), int(y * H)))

    def rect_rel(x, y, w, h, rgba):
        d.rectangle((int(x * W), int(y * H), int((x + w) * W), int((y + h) * H)), fill=rgba)

    def text_rel(txt, x, y, size, rgba, align=0):
        f = load_font(size * H, False)
        anc = "lt" if align == 0 else ("mt" if align == 1 else "rt")
        d.text((int(x * W), int(y * H)), txt, fill=rgba, font=f, anchor=anc)

    aspect = H / float(W)
    wx, wy, ww, wh = 0.085, 0.080, 0.830, 0.840
    rect_rel(wx - 0.001, wy - 0.001, ww + 0.002, wh + 0.002, (38, 43, 51, 255))
    rect_rel(wx, wy, ww, wh, (16, 18, 21, 250))
    rect_rel(wx, wy, ww, 0.003, (29, 185, 84, 255))

    barH = 0.112
    sideW = ww * 0.225
    contentH = wh - barH

    # Sidebar
    sx, sy, sw, sh = wx, wy + 0.003, sideW, contentH - 0.003
    rect_rel(sx, sy, sw, sh, (9, 10, 12, 245))
    pad = 0.012
    lgH = 0.034
    lgW = lgH * aspect
    paste_rel(os.path.join(UI_DIR, "spotify_logo.png"), sx + pad, sy + 0.015, lgW, lgH)
    text_rel("KOZMOS", sx + pad + lgW + 0.008, sy + 0.014, 0.0185, (245, 247, 250, 255), 0)
    text_rel("SPOTIFY", sx + pad + lgW + 0.008, sy + 0.032, 0.0125, (30, 215, 96, 255), 0)

    # Headphone card
    stY, stH, cardW = sy + 0.054, 0.062, sw - pad * 2
    rect_rel(sx + pad, stY, cardW, stH, (26, 29, 34, 238))
    rect_rel(sx + pad, stY, 0.0025, stH, (29, 185, 84, 255))
    paste_rel(os.path.join(UI_DIR, "ic_headphones.png"), sx + pad + 0.008, stY + 0.008, 0.019 * aspect, 0.019)
    text_rel("Kulaklık Takılı", sx + pad + 0.019 * aspect + 0.014, stY + 0.009, 0.013, (30, 215, 96, 255), 0)
    rect_rel(sx + pad + 0.006, stY + 0.033, cardW - 0.012, 0.023, (22, 58, 36, 255))
    text_rel("Kulaklığı Çıkar", sx + sw * 0.5, stY + 0.037, 0.012, (245, 247, 250, 255), 1)

    # Live Radio Switcher card
    crY, crH = stY + stH + 0.008, 0.064
    rect_rel(sx + pad, crY, cardW, crH, (26, 29, 34, 238))
    rect_rel(sx + pad, crY, 0.0025, crH, (29, 185, 84, 255))
    text_rel("CANLI RADYO (OYUN)", sx + pad + 0.008, crY + 0.005, 0.0105, (109, 117, 130, 255), 0)
    text_rel("Flash FM", sx + pad + 0.008, crY + 0.0185, 0.0128, (245, 247, 250, 255), 0)
    rbY, rbH, navBtnW = crY + 0.037, 0.021, 0.030
    midBtnX = sx + pad + 0.006 + navBtnW + 0.004
    midBtnW = cardW - 0.012 - (navBtnW + 0.004) * 2
    rect_rel(sx + pad + 0.006, rbY, navBtnW, rbH, (34, 39, 47, 255))
    text_rel("<", sx + pad + 0.006 + navBtnW * 0.5, rbY + 0.003, 0.012, (245, 247, 250, 255), 1)
    rect_rel(midBtnX, rbY, midBtnW, rbH, (22, 58, 36, 255))
    text_rel("Kapat", midBtnX + midBtnW * 0.5, rbY + 0.003, 0.0115, (245, 247, 250, 255), 1)
    rect_rel(midBtnX + midBtnW + 0.004, rbY, navBtnW, rbH, (34, 39, 47, 255))
    text_rel(">", midBtnX + midBtnW + 0.004 + navBtnW * 0.5, rbY + 0.003, 0.012, (245, 247, 250, 255), 1)

    navs = [
        ("Ana Sayfa", "ic_home.png", False),
        ("İstasyon / Albüm", "ic_album.png", True),
        ("Sanatçılar", "ic_artist.png", False),
        ("Tüm Şarkılar", "ic_music.png", False),
        ("Favorilerim", "ic_heart_on.png", False),
    ]
    ny = crY + crH + 0.010
    for label, ic, active in navs:
        if active:
            rect_rel(sx + 0.006, ny, sw - 0.012, 0.033, (22, 46, 32, 255))
            rect_rel(sx + 0.006, ny + 0.004, 0.003, 0.025, (29, 185, 84, 255))
        paste_rel(os.path.join(UI_DIR, ic), sx + pad + 0.004, ny + 0.0075, 0.018 * aspect, 0.018)
        text_rel(label, sx + pad + 0.018 * aspect + 0.012, ny + 0.0075, 0.0145, (245, 247, 250, 255) if active else (168, 176, 188, 255), 0)
        ny += 0.035

    ny += 0.010
    rect_rel(sx + pad, ny, cardW, 0.001, (255, 255, 255, 24))
    ny += 0.010
    text_rel("ÇALMA LİSTELERİM", sx + pad, ny + 0.004, 0.012, (109, 117, 130, 255), 0)
    rect_rel(sx + sw - pad - 0.072, ny, 0.072, 0.025, (22, 58, 36, 255))
    text_rel("+ Yeni Albüm", sx + sw - pad - 0.036, ny + 0.005, 0.012, (245, 247, 250, 255), 1)
    for i, pname in enumerate(["Gece Sürüşü Mix", "Vice Beach Vibes"]):
        py = ny + 0.032 + i * 0.034
        paste_rel(os.path.join(UI_DIR, "ic_playlist.png"), sx + pad, py + 0.007, 0.016 * aspect, 0.016)
        text_rel(pname, sx + pad + 0.016 * aspect + 0.009, py + 0.0065, 0.014, (168, 176, 188, 255), 0)

    # Main Content: Flash FM Album Detail with real tracks from catalog.tsv
    mx, my, mw, mh = wx + sideW + 0.002, wy + 0.003, ww - sideW - 0.002, contentH - 0.003
    rows = [r for r in csv.DictReader(open(CATALOG, encoding="utf-8"), delimiter="\t") if r["station_id"] == "flash_fm"]
    topY = my + 0.014
    innerW = mw - 0.032
    heroH = 0.145
    rect_rel(mx + 0.016, topY, innerW, heroH, (30, 36, 43, 255))
    paste_rel(os.path.join(ART_DIR, "flash_fm.png"), mx + 0.030, topY + 0.013, 0.118 * aspect, 0.118)
    tx = mx + 0.016 + 0.118 * aspect + 0.028
    text_rel("RADYO İSTASYONU / ALBÜM", tx, topY + 0.014, 0.012, (30, 215, 96, 255), 0)
    text_rel("Flash FM", tx, topY + 0.032, 0.026, (245, 247, 250, 255), 0)
    text_rel(f"Pop & Dance • {len(rows)} şarkı", tx, topY + 0.068, 0.0135, (168, 176, 188, 255), 0)
    rect_rel(tx, topY + 0.095, 0.088, 0.036, (29, 185, 84, 255))
    text_rel("ÇAL", tx + 0.044, topY + 0.1035, 0.0145, (9, 11, 12, 255), 1)
    rect_rel(tx + 0.098, topY + 0.095, 0.096, 0.036, (38, 42, 48, 255))
    text_rel("KARIŞTIR", tx + 0.098 + 0.048, topY + 0.1035, 0.014, (245, 247, 250, 255), 1)

    tblY = topY + heroH + 0.012
    listY = tblY + 0.032
    rowH = 0.046
    for i, r in enumerate(rows[:9]):
        ry = listY + i * rowH
        isCur = (i == 2)
        if isCur:
            rect_rel(mx + 0.016, ry, innerW - 0.008, rowH - 0.003, (20, 42, 29, 255))
        paste_rel(os.path.join(ART_DIR, "flash_fm.png"), mx + 0.058, ry + 0.0045, 0.034 * aspect, 0.034)
        text_rel(str(i + 1), mx + 0.026, ry + 0.013, 0.013, (30, 215, 96, 255) if isCur else (109, 117, 130, 255), 0)
        ttx = mx + 0.058 + 0.034 * aspect + 0.010
        text_rel(r["title"][:34], ttx, ry + 0.006, 0.0145, (30, 215, 96, 255) if isCur else (245, 247, 250, 255), 0)
        text_rel(r["artist"][:38], ttx, ry + 0.0235, 0.012, (168, 176, 188, 255), 0)
        text_rel(r["station_name"], mx + 0.016 + innerW * 0.55, ry + 0.014, 0.013, (168, 176, 188, 255), 0)
        sec = int(r["duration_ms"]) // 1000
        text_rel(f"{sec//60}:{sec%60:02d}", mx + 0.016 + innerW - 0.095, ry + 0.014, 0.013, (168, 176, 188, 255), 2)
        paste_rel(os.path.join(UI_DIR, "ic_heart_on.png" if isCur else "ic_heart.png"), mx + 0.016 + innerW - 0.078, ry + 0.0135, 0.019 * aspect, 0.019)
        paste_rel(os.path.join(UI_DIR, "ic_plus.png"), mx + 0.016 + innerW - 0.050, ry + 0.0135, 0.019 * aspect, 0.019)

    # Bottom Bar
    bx, by, bw, bh = wx, wy + contentH + 0.001, ww, barH - 0.001
    rect_rel(bx, by, bw, bh, (20, 22, 26, 248))
    cur = rows[2] if len(rows) > 2 else rows[0]
    paste_rel(os.path.join(ART_DIR, "flash_fm.png"), bx + 0.014, by + 0.011, (bh - 0.022) * aspect, bh - 0.022)
    btx = bx + 0.014 + (bh - 0.022) * aspect + 0.010
    text_rel(cur["title"], btx, by + 0.022, 0.0155, (245, 247, 250, 255), 0)
    text_rel(cur["artist"][:28], btx, by + 0.045, 0.0125, (168, 176, 188, 255), 0)
    text_rel(cur["station_name"], btx, by + 0.066, 0.011, (29, 185, 84, 255), 0)

    cx = bx + bw * 0.50
    bigH, bigW = 0.038, 0.038 * aspect
    smH, smW = 0.022, 0.022 * aspect
    rect_rel(cx - bigW * 0.5 - 0.002, by + 0.012, bigW + 0.004, bigH + 0.004, (29, 185, 84, 255))
    paste_rel(os.path.join(UI_DIR, "ic_pause.png"), cx - bigW * 0.34, by + 0.014 + bigH * 0.16, bigW * 0.68, bigH * 0.68)
    for dx, ic in [(-0.022, "ic_back10.png"), (-0.047, "ic_prev.png"), (-0.074, "ic_shuffle_on.png"),
                   (0.022, "ic_fwd10.png"), (0.047, "ic_next.png"), (0.074, "ic_repeat_on.png")]:
        xC = cx + (dx - bigW * 0.5 if dx < 0 else dx + bigW * 0.5)
        paste_rel(os.path.join(UI_DIR, ic), xC - smW * 0.5, by + 0.014 + (bigH - smH) * 0.5, smW, smH)

    barW = bw * 0.36
    barX = cx - barW * 0.5
    barY = by + 0.074
    rect_rel(barX, barY, barW, 0.005, (255, 255, 255, 42))
    rect_rel(barX, barY, barW * 0.38, 0.005, (29, 185, 84, 255))
    text_rel("1:04", barX - 0.008, barY - 0.005, 0.012, (168, 176, 188, 255), 2)
    text_rel("2:49", barX + barW + 0.008, barY - 0.005, 0.012, (168, 176, 188, 255), 0)

    canvas.save(OUT_IMG, "PNG")
    print(f"Wrote {OUT_IMG}")


if __name__ == "__main__":
    main()
