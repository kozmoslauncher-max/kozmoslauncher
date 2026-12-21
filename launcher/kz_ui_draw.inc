// Ortak GDI+ cizim bilesenleri — minimalist mat karbon + sicak bronz-altin tasarim sistemi

static void WinCtrlIcon(Graphics& g, REAL cx, REAL cy, REAL r, const Pen& p, int kind) {
    if (kind == 0) {
        g.DrawLine(&p, cx - r, cy + 0.8f, cx + r, cy + 0.8f);
    } else if (kind == 1) {
        g.DrawRectangle(&p, cx - r * 0.80f, cy - r * 0.80f, r * 1.60f, r * 1.60f);
    } else if (kind == 2) {
        REAL off = r * 0.24f;
        g.DrawRectangle(&p, cx - r * 0.76f + off, cy - r * 0.76f - off, r * 1.30f, r * 1.30f);
        SolidBrush fill(Color(255, 11, 12, 15));
        g.FillRectangle(&fill, cx - r * 0.76f - off, cy - r * 0.76f + off, r * 1.30f, r * 1.30f);
        g.DrawRectangle(&p, cx - r * 0.76f - off, cy - r * 0.76f + off, r * 1.30f, r * 1.30f);
    } else {
        g.DrawLine(&p, cx - r * 0.74f, cy - r * 0.74f, cx + r * 0.74f, cy + r * 0.74f);
        g.DrawLine(&p, cx + r * 0.74f, cy - r * 0.74f, cx - r * 0.74f, cy + r * 0.74f);
    }
}

namespace ui {

// High-contrast obsidian & warm Kozmos accent palette
static const Color kBg(255, 13, 15, 20);
static const Color kRail(255, 16, 18, 25);
static const Color kSurface(255, 22, 25, 33);
static const Color kSurfaceHi(255, 30, 34, 45);
static const Color kBorder(255, 42, 47, 60);
static const Color kGold(255, 238, 168, 76);
static const Color kGoldDim(255, 194, 128, 62);
static const Color kAccent(255, 232, 118, 34);
static const Color kDiscord(255, 88, 101, 242);
static const Color kGreen(255, 74, 201, 134);
static const Color kRed(255, 224, 86, 98);
static const Color kText(255, 245, 247, 251);
static const Color kSub(255, 178, 186, 200);
static const Color kDim(255, 130, 139, 156);

struct AccentTheme {
    Color top, bot, rim, bright, soft;
};
static int g_accentIdx = 0; // 0=turuncu, 1=altin, 2=mavi, 3=yesil
static inline const AccentTheme& Theme() {
    static const AccentTheme kThemes[4] = {
        {Color(255, 236, 120, 34), Color(255, 208, 88, 20),  Color(255, 246, 154, 72),  Color(255, 242, 170, 82),  Color(255, 232, 118, 34)}, // Kozmos Turuncu
        {Color(255, 224, 166, 52), Color(255, 186, 128, 26), Color(255, 248, 204, 110), Color(255, 244, 194, 92),  Color(255, 224, 166, 52)}, // Vice Altin
        {Color(255, 48, 116, 238), Color(255, 28, 82, 196),  Color(255, 104, 162, 255), Color(255, 108, 172, 255), Color(255, 48, 116, 238)}, // Polis Mavi
        {Color(255, 34, 174, 114), Color(255, 20, 132, 82),  Color(255, 84, 218, 156),  Color(255, 92, 224, 160),  Color(255, 34, 174, 114)}  // Zumrut Yesil
    };
    int i = (g_accentIdx >= 0 && g_accentIdx < 4) ? g_accentIdx : 0;
    return kThemes[i];
}
static inline void SetAccentByName(const std::string& v) {
    if (v == "altin") g_accentIdx = 1;
    else if (v == "mavi") g_accentIdx = 2;
    else if (v == "yesil") g_accentIdx = 3;
    else g_accentIdx = 0;
}

// Legacy aliases mapped to warm gold / carbon so no neon magenta/cyan leaks anywhere
static const Color kPink = kGold;
static const Color kCoral = kGold;
static const Color kOrange = kGoldDim;
static const Color kCyan = kGold;
static const Color kInk = kBg;

static inline Color A(const Color& c, int a) {
    return Color(static_cast<BYTE>(std::max(0, std::min(255, a))), c.GetR(), c.GetG(), c.GetB());
}

static StringFormat* Typo() {
    static StringFormat* f = nullptr;
    if (!f) {
        f = StringFormat::GenericTypographic()->Clone();
        f->SetFormatFlags(f->GetFormatFlags() | StringFormatFlagsMeasureTrailingSpaces | StringFormatFlagsNoWrap);
    }
    return f;
}

static bool HasFont(const wchar_t* name) {
    FontFamily f(name);
    return f.GetLastStatus() == Ok && f.IsAvailable();
}
static const wchar_t* DisplayFamily() {
    if (kzl::g_lang == kzl::L_ZH) return L"Microsoft YaHei UI";
    static int avail = -1;
    if (avail < 0) avail = HasFont(L"Segoe UI Variable Display") ? 1 : 0;
    return avail ? L"Segoe UI Variable Display" : L"Segoe UI Semibold";
}
static const wchar_t* BodyFamily() {
    if (kzl::g_lang == kzl::L_ZH) return L"Microsoft YaHei UI";
    static int avail = -1;
    if (avail < 0) avail = HasFont(L"Segoe UI Variable Text") ? 1 : 0;
    return avail ? L"Segoe UI Variable Text" : L"Segoe UI";
}
static const wchar_t* HeavyFamily() { return DisplayFamily(); }
static const wchar_t* SemiFamily() { return BodyFamily(); }

static REAL TextW(Graphics& g, const std::wstring& t, const Font& f) {
    if (t.empty()) return 0;
    RectF r;
    g.MeasureString(t.c_str(), static_cast<INT>(t.size()), &f, PointF(0, 0), Typo(), &r);
    return r.Width;
}
static REAL TrackW(Graphics& g, const std::wstring& t, const Font& f, REAL tr) {
    if (t.empty()) return 0;
    if (tr <= 0.4f) return TextW(g, t, f);
    REAL w = 0;
    for (size_t i = 0; i < t.size(); ++i) w += TextW(g, t.substr(i, 1), f);
    return w + tr * static_cast<REAL>(t.size() - 1);
}
static void Track(Graphics& g, const std::wstring& t, const Font& f, REAL x, REAL y, const Brush& b, REAL tr) {
    if (t.empty()) return;
    if (tr <= 0.4f) {
        g.DrawString(t.c_str(), static_cast<INT>(t.size()), &f, PointF(std::round(x), std::round(y)), Typo(), &b);
        return;
    }
    REAL py = std::round(y);
    for (size_t i = 0; i < t.size(); ++i) {
        std::wstring ch = t.substr(i, 1);
        g.DrawString(ch.c_str(), 1, &f, PointF(std::round(x), py), Typo(), &b);
        x += TextW(g, ch, f) + tr;
    }
}
static void Text(Graphics& g, const std::wstring& t, const Font& f, REAL x, REAL y, const Brush& b) {
    g.DrawString(t.c_str(), static_cast<INT>(t.size()), &f, PointF(std::round(x), std::round(y)), Typo(), &b);
}
static std::wstring Ellipsize(Graphics& g, std::wstring t, const Font& f, REAL maxW) {
    if (TextW(g, t, f) <= maxW) return t;
    while (!t.empty() && TextW(g, t + L"\u2026", f) > maxW) t.pop_back();
    return t + L"\u2026";
}
static std::wstring Upper(std::wstring t) {
    if (!t.empty()) CharUpperBuffW(&t[0], static_cast<DWORD>(t.size()));
    return t;
}

static void RoundPath(GraphicsPath& gp, REAL x, REAL y, REAL w, REAL h, REAL r) { AddRoundRectPath(gp, x, y, w, h, r); }
static void FillRound(Graphics& g, REAL x, REAL y, REAL w, REAL h, REAL r, const Brush& b) {
    GraphicsPath gp;
    RoundPath(gp, x, y, w, h, r);
    g.FillPath(&b, &gp);
}
static void StrokeRound(Graphics& g, REAL x, REAL y, REAL w, REAL h, REAL r, const Pen& p) {
    GraphicsPath gp;
    RoundPath(gp, x, y, w, h, r);
    g.DrawPath(&p, &gp);
}
static LinearGradientBrush* Vice(REAL x0, REAL x1, int alpha = 255) {
    return new LinearGradientBrush(PointF(x0, 0), PointF(x1 + 1.0f, 0), A(kGold, alpha), A(kGoldDim, alpha));
}

static void DrawKozmosMark(Graphics& g, Image* emblem, REAL x, REAL y, REAL sz, float alpha = 1.0f) {
    const float a = std::max(0.0f, std::min(1.0f, alpha));
    if (a <= 0.004f) return;
    const REAL h = sz * (272.0f / 284.0f);
    if (emblem && emblem->GetLastStatus() == Ok) {
        if (a < 0.999f) {
            ColorMatrix cm = {
                1.0f, 0.0f, 0.0f, 0.0f, 0.0f,
                0.0f, 1.0f, 0.0f, 0.0f, 0.0f,
                0.0f, 0.0f, 1.0f, 0.0f, 0.0f,
                0.0f, 0.0f, 0.0f, a,    0.0f,
                0.0f, 0.0f, 0.0f, 0.0f, 1.0f
            };
            ImageAttributes ia;
            ia.SetColorMatrix(&cm, ColorMatrixFlagsDefault, ColorAdjustTypeBitmap);
            g.DrawImage(emblem, RectF(x, y, sz, h), 10.0f, 10.0f, 284.0f, 272.0f, UnitPixel, &ia);
        } else {
            g.DrawImage(emblem, RectF(x, y, sz, h), 10.0f, 10.0f, 284.0f, 272.0f, UnitPixel);
        }
        return;
    }
    // Crisp vector fallback matching K-star emblem silhouette
    const BYTE ba = static_cast<BYTE>(255.0f * a);
    SolidBrush sqBg(Color(ba, 20, 21, 25));
    Pen sqBd(Color(ba, 223, 170, 98), std::max(1.1f, sz * 0.045f));
    FillRound(g, x, y, sz, h, sz * 0.20f, sqBg);
    StrokeRound(g, x, y, sz, h, sz * 0.20f, sqBd);
    SolidBrush wb(Color(ba, 244, 245, 248));
    REAL kw = sz * 0.44f, kh = h * 0.50f, kx = x + sz * 0.20f, ky = y + h * 0.24f;
    PointF stem[4] = {{kx, ky}, {kx + 0.29f * kw, ky}, {kx + 0.29f * kw, ky + kh}, {kx, ky + kh}};
    PointF arm[4]  = {{kx + 0.27f * kw, ky + 0.44f * kh}, {kx + 0.68f * kw, ky}, {kx + 1.02f * kw, ky}, {kx + 0.48f * kw, ky + 0.53f * kh}};
    PointF leg[4]  = {{kx + 0.44f * kw, ky + 0.47f * kh}, {kx + 0.64f * kw, ky + 0.42f * kh}, {kx + 0.96f * kw, ky + kh}, {kx + 0.65f * kw, ky + kh}};
    g.FillPolygon(&wb, stem, 4);
    g.FillPolygon(&wb, arm, 4);
    g.FillPolygon(&wb, leg, 4);
    REAL scx = x + sz * 0.72f, scy = y + h * 0.71f, sr = sz * 0.145f;
    PointF sp[10];
    for (int i = 0; i < 10; ++i) {
        REAL ang = -1.5707963f + i * 0.6283185f;
        REAL rr = (i % 2 == 0) ? sr : sr * 0.44f;
        sp[i] = PointF(scx + rr * cosf(ang), scy + rr * sinf(ang));
    }
    g.FillPolygon(&wb, sp, 10);
}

static REAL Keycap(Graphics& g, const std::wstring& t, REAL x, REAL yMid, REAL s) {
    FontFamily ff(BodyFamily());
    Font f(&ff, std::max(8.2f, 8.4f * s), FontStyleBold, UnitPoint);
    REAL w = TextW(g, t, f) + 14.0f * s, h = 21.0f * s;
    SolidBrush bg(Color(255, 28, 32, 41));
    Pen bd(Color(255, 45, 50, 63), 1.0f);
    FillRound(g, x, yMid - h * 0.5f, w, h, 5.0f * s, bg);
    StrokeRound(g, x, yMid - h * 0.5f, w, h, 5.0f * s, bd);
    SolidBrush tb(Color(255, 221, 225, 234));
    StringFormat sc;
    sc.SetAlignment(StringAlignmentCenter);
    sc.SetLineAlignment(StringAlignmentCenter);
    g.DrawString(t.c_str(), -1, &f, RectF(x, yMid - h * 0.5f, w, h), &sc, &tb);
    return w;
}

static void PlayIcon(Graphics& g, REAL cx, REAL cy, REAL sz, const Brush& b) {
    PointF p[3] = {PointF(cx - sz * 0.42f, cy - sz * 0.52f), PointF(cx - sz * 0.42f, cy + sz * 0.52f), PointF(cx + sz * 0.58f, cy)};
    g.FillPolygon(&b, p, 3);
}
static void GlobeIcon(Graphics& g, REAL cx, REAL cy, REAL r, const Pen& p) {
    g.DrawEllipse(&p, cx - r, cy - r, 2 * r, 2 * r);
    g.DrawEllipse(&p, cx - r * 0.45f, cy - r, r * 0.9f, 2 * r);
    g.DrawLine(&p, cx - r, cy, cx + r, cy);
}
static void Chevron(Graphics& g, REAL cx, REAL cy, REAL r, const Pen& p, int dir) {
    PointF a, b, c;
    if (dir == 0) { a = PointF(cx - r, cy - r * 0.5f); b = PointF(cx, cy + r * 0.5f); c = PointF(cx + r, cy - r * 0.5f); }
    else if (dir == 1) { a = PointF(cx + r * 0.5f, cy - r); b = PointF(cx - r * 0.5f, cy); c = PointF(cx + r * 0.5f, cy + r); }
    else { a = PointF(cx - r * 0.5f, cy - r); b = PointF(cx + r * 0.5f, cy); c = PointF(cx - r * 0.5f, cy + r); }
    PointF pts[3] = {a, b, c};
    g.DrawLines(&p, pts, 3);
}
static void StarIcon(Graphics& g, REAL cx, REAL cy, REAL r, const Brush& b) {
    PointF pts[10];
    for (int i = 0; i < 10; ++i) {
        REAL a = -1.5707963f + i * 0.6283185f, rr = (i % 2 == 0) ? r : r * 0.45f;
        pts[i] = PointF(cx + rr * cosf(a), cy + rr * sinf(a));
    }
    g.FillPolygon(&b, pts, 10);
}
static void CheckIcon(Graphics& g, REAL cx, REAL cy, REAL r, const Pen& p) {
    PointF pts[3] = {PointF(cx - r, cy), PointF(cx - r * 0.3f, cy + r * 0.7f), PointF(cx + r, cy - r * 0.7f)};
    g.DrawLines(&p, pts, 3);
}

static void WinCtrlBtn(Graphics& g, int id, REAL x, REAL y, REAL w, REAL h, int kind, REAL s, bool closeDanger = false) {
    float hv = g_animUi.GetHover(id);
    bool hov = (g_hoverId == id || hv > 0.1f);
    if (hv > 0.02f) {
        Color baseCol = closeDanger
            ? Color(static_cast<BYTE>(255 * hv), 201, 59, 71)
            : Color(static_cast<BYTE>(255 * hv), 30, 33, 43);
        SolidBrush bg(baseCol);
        FillRound(g, x, y, w, h, 6.0f * s, bg);
    }
    Pen ip(hov ? Color(255, 245, 247, 250) : Color(255, 138, 146, 160), 1.4f * s);
    ip.SetLineCap(LineCapRound, LineCapRound, DashCapFlat);
    WinCtrlIcon(g, x + w * 0.5f, y + h * 0.5f, 4.8f * s, ip, kind);
    g_hitZones.push_back({id, RectF(x, y, w, h)});
}

// Warm Kozmos orange primary CTA
static void PrimaryBtn(Graphics& g, int id, REAL x, REAL y, REAL w, REAL h, const std::wstring& label, REAL s, bool play = false, bool enabled = true) {
    float hv = enabled ? g_animUi.GetHover(id) : 0.0f;
    bool prs = enabled && g_pressedId == id;
    REAL rad = 7.0f * s;
    if (enabled) {
        const AccentTheme& th = Theme();
        if (prs) {
            SolidBrush fill(Color(255,
                static_cast<BYTE>(std::max(0, static_cast<int>(th.bot.GetR()) - 18)),
                static_cast<BYTE>(std::max(0, static_cast<int>(th.bot.GetG()) - 14)),
                static_cast<BYTE>(std::max(0, static_cast<int>(th.bot.GetB()) - 10))));
            FillRound(g, x, y, w, h, rad, fill);
        } else {
            Color cTop(255,
                       static_cast<BYTE>(std::min(255.0f, th.top.GetR() + 14.0f * hv)),
                       static_cast<BYTE>(std::min(255.0f, th.top.GetG() + 18.0f * hv)),
                       static_cast<BYTE>(std::min(255.0f, th.top.GetB() + 14.0f * hv)));
            Color cBot(255,
                       static_cast<BYTE>(std::min(255.0f, th.bot.GetR() + 14.0f * hv)),
                       static_cast<BYTE>(std::min(255.0f, th.bot.GetG() + 14.0f * hv)),
                       static_cast<BYTE>(std::min(255.0f, th.bot.GetB() + 8.0f * hv)));
            LinearGradientBrush grad(PointF(x, y), PointF(x, y + h), cTop, cBot);
            FillRound(g, x, y, w, h, rad, grad);
        }
        Pen rim(A(th.rim, 100), 1.0f);
        StrokeRound(g, x, y, w, h, rad, rim);
    } else {
        SolidBrush b(Color(255, 27, 30, 38));
        FillRound(g, x, y, w, h, rad, b);
        Pen rim(Color(255, 38, 42, 53), 1.0f);
        StrokeRound(g, x, y, w, h, rad, rim);
    }
    FontFamily ff(BodyFamily());
    Font f(&ff, 10.2f * s, FontStyleBold, UnitPoint);
    SolidBrush tb(enabled ? Color(255, 255, 255, 255) : Color(255, 88, 96, 110));
    REAL tw = TextW(g, label, f);
    REAL iconW = play ? 17.0f * s : 0.0f;
    REAL tx = x + (w - tw - iconW) * 0.5f + iconW;
    REAL ty = y + (h - f.GetHeight(&g)) * 0.5f - 0.5f;
    if (play) PlayIcon(g, tx - 11.0f * s, y + h * 0.5f, 7.6f * s, tb);
    Text(g, label, f, tx, ty, tb);
    if (enabled) g_hitZones.push_back({id, RectF(x, y, w, h)});
}

// Flat matte carbon secondary button
static void GhostBtn(Graphics& g, int id, REAL x, REAL y, REAL w, REAL h, const std::wstring& label, REAL s, bool danger = false, bool dot = false) {
    float hv = g_animUi.GetHover(id);
    bool prs = g_pressedId == id;
    REAL rad = 7.0f * s;
    Color bgC = danger
        ? (prs ? Color(255, 24, 15, 18) : Color(255, static_cast<BYTE>(29 + 14 * hv), static_cast<BYTE>(20 + 6 * hv), static_cast<BYTE>(23 + 6 * hv)))
        : (prs ? Color(255, 20, 23, 29) : Color(255, static_cast<BYTE>(24 + 10 * hv), static_cast<BYTE>(27 + 11 * hv), static_cast<BYTE>(34 + 15 * hv)));
    Color bdC = danger
        ? Color(255, static_cast<BYTE>(78 + 38 * hv), static_cast<BYTE>(36 + 10 * hv), static_cast<BYTE>(43 + 10 * hv))
        : Color(255, static_cast<BYTE>(43 + 23 * hv), static_cast<BYTE>(48 + 24 * hv), static_cast<BYTE>(61 + 30 * hv));
    SolidBrush bg(bgC);
    Pen bd(bdC, 1.0f);
    FillRound(g, x, y, w, h, rad, bg);
    StrokeRound(g, x, y, w, h, rad, bd);
    FontFamily ff(BodyFamily());
    Font f(&ff, 9.6f * s, FontStyleBold, UnitPoint);
    SolidBrush tb(danger ? Color(255, 240, 138, 147) : Color(255, 229, 232, 238));
    REAL tw = TextW(g, label, f);
    Text(g, label, f, x + (w - tw) * 0.5f, y + (h - f.GetHeight(&g)) * 0.5f - 0.5f, tb);
    if (dot) {
        SolidBrush d(kGold);
        g.FillEllipse(&d, x + w - 13.0f * s, y + 7.0f * s, 6.5f * s, 6.5f * s);
    }
    g_hitZones.push_back({id, RectF(x, y, w, h)});
}

// Authentic Discord Blurple button
static void DiscordBtn(Graphics& g, int id, REAL x, REAL y, REAL w, REAL h, const std::wstring& label, REAL s) {
    float hv = g_animUi.GetHover(id);
    bool prs = g_pressedId == id;
    REAL rad = 7.0f * s;
    Color bgC = prs ? Color(255, 71, 82, 196)
                    : Color(255,
                            static_cast<BYTE>(std::min(255.0f, 88.0f + 16.0f * hv)),
                            static_cast<BYTE>(std::min(255.0f, 101.0f + 16.0f * hv)),
                            static_cast<BYTE>(std::min(255.0f, 242.0f + 13.0f * hv)));
    Color bdC = Color(255,
                      static_cast<BYTE>(std::min(255.0f, 116.0f + 20.0f * hv)),
                      static_cast<BYTE>(std::min(255.0f, 128.0f + 20.0f * hv)),
                      255);
    SolidBrush bg(bgC);
    Pen bd(bdC, 1.0f);
    FillRound(g, x, y, w, h, rad, bg);
    StrokeRound(g, x, y, w, h, rad, bd);

    FontFamily ff(BodyFamily());
    Font f(&ff, 9.2f * s, FontStyleBold, UnitPoint);
    REAL tw = TextW(g, label, f);
    REAL iconSz = 12.6f * s, gap = 7.0f * s;
    REAL totalW = iconSz * 1.24f + gap + tw;
    REAL sx = x + (w - totalW) * 0.5f;
    kzfx::DrawDiscordIcon(g, sx + iconSz * 0.62f, y + h * 0.5f, iconSz,
                          Color(255, 255, 255, 255), bgC);
    SolidBrush tb(Color(255, 255, 255, 255));
    Text(g, label, f, sx + iconSz * 1.24f + gap, y + (h - f.GetHeight(&g)) * 0.5f - 0.5f, tb);
    g_hitZones.push_back({id, RectF(x, y, w, h)});
}

static void DangerBtn(Graphics& g, int id, REAL x, REAL y, REAL w, REAL h, const std::wstring& label, REAL s) {
    float hv = g_animUi.GetHover(id);
    bool prs = g_pressedId == id;
    REAL rad = 7.0f * s;
    Color bgC = prs ? Color(255, 178, 46, 58)
                    : Color(255, static_cast<BYTE>(201 + 18 * hv), static_cast<BYTE>(59 + 13 * hv), static_cast<BYTE>(71 + 13 * hv));
    SolidBrush b(bgC);
    FillRound(g, x, y, w, h, rad, b);
    FontFamily ff(BodyFamily());
    Font f(&ff, 9.6f * s, FontStyleBold, UnitPoint);
    SolidBrush tb(Color(255, 255, 255, 255));
    REAL tw = TextW(g, label, f);
    Text(g, label, f, x + (w - tw) * 0.5f, y + (h - f.GetHeight(&g)) * 0.5f - 0.5f, tb);
    g_hitZones.push_back({id, RectF(x, y, w, h)});
}

// Elevated matte modal panel (no neon top bar, no white gloss)
static void Panel(Graphics& g, REAL x, REAL y, REAL w, REAL h, REAL s) {
    SolidBrush sh(Color(110, 0, 0, 0));
    FillRound(g, x, y + 6.0f * s, w, h + 4.0f * s, 12.0f * s, sh);
    SolidBrush bg(Color(244, 21, 24, 32));
    FillRound(g, x, y, w, h, 10.0f * s, bg);
    Pen bd(Color(255, 52, 58, 74), 1.0f);
    StrokeRound(g, x, y, w, h, 10.0f * s, bd);
}

static void Eyebrow(Graphics& g, const std::wstring& t, REAL x, REAL y, REAL s, bool /*bar*/ = true) {
    FontFamily ff(BodyFamily());
    Font f(&ff, std::max(8.0f, 8.4f * s), FontStyleBold, UnitPoint);
    SolidBrush tb(Color(255, 122, 130, 146));
    Text(g, t, f, x, y, tb);
}

static void Toast(Graphics& g, REAL sw, REAL s) {
    if (g_toastMsg.empty() || GetTickCount64() >= g_toastExpireTick) return;
    FontFamily ff(BodyFamily());
    Font f(&ff, std::max(9.4f, 9.8f * s), FontStyleRegular, UnitPoint);
    REAL w = TextW(g, g_toastMsg, f) + 46.0f * s, h = 40.0f * s, x = (sw - w) * 0.5f, y = 56.0f * s;
    SolidBrush bg(Color(250, 24, 27, 34));
    FillRound(g, x, y, w, h, 8.0f * s, bg);
    Pen bd(Color(255, 46, 51, 64), 1.0f);
    StrokeRound(g, x, y, w, h, 8.0f * s, bd);
    SolidBrush bar(Theme().bright);
    FillRound(g, x + 10.0f * s, y + 10.0f * s, 2.5f * s, h - 20.0f * s, 1.25f * s, bar);
    SolidBrush tb(kText);
    Text(g, g_toastMsg, f, x + 22.0f * s, y + (h - f.GetHeight(&g)) * 0.5f, tb);
}

static void Brand(Graphics& g, REAL s) {
    REAL x = 22.0f * s, y = 9.0f * s;
    DrawKozmosMark(g, g_introImg, x, y, 22.0f * s);
    x += 30.0f * s;
    FontFamily df(DisplayFamily());
    Font kfont(&df, 11.5f * s, FontStyleBold, UnitPoint);
    SolidBrush tb(kText);
    Text(g, L"Kozmos", kfont, x, y + 1.0f * s, tb);
}

static void Grain(Graphics& g, REAL sw, REAL sh) {
    Bitmap noise(128, 128, PixelFormat32bppARGB);
    unsigned v = 0x2545F491u;
    for (int yy = 0; yy < 128; ++yy)
        for (int xx = 0; xx < 128; ++xx) {
            v ^= v << 13; v ^= v >> 17; v ^= v << 5;
            BYTE c = static_cast<BYTE>(v & 0xFF);
            noise.SetPixel(xx, yy, Color(static_cast<BYTE>(3), c, c, c));
        }
    TextureBrush tb(&noise, WrapModeTile);
    g.FillRectangle(&tb, 0.0f, 0.0f, sw, sh);
}

// Crisp elevated obsidian card with subtle top edge sheen
static void GlassCard(Graphics& g, REAL x, REAL y, REAL w, REAL h, REAL r, int alpha = 255, const Color* borderCol = nullptr) {
    int a = (alpha == 255) ? 250 : std::min(255, alpha);
    SolidBrush bg(Color(static_cast<BYTE>(a), 22, 25, 33));
    FillRound(g, x, y, w, h, r, bg);
    Pen bd(borderCol ? *borderCol : Color(255, 44, 50, 65), 1.0f);
    StrokeRound(g, x, y, w, h, r, bd);
    if (w > r * 2.0f + 4.0f) {
        Pen topHi(Color(22, 255, 255, 255), 1.0f);
        g.DrawLine(&topHi, x + r, y + 1.0f, x + w - r, y + 1.0f);
    }
}

static void GitHubIcon(Graphics& g, REAL cx, REAL cy, REAL r, const Color& col, const Color& cutout = Color(255, 24, 27, 34)) {
    SolidBrush b(col);
    g.FillEllipse(&b, cx - r, cy - r, r * 2.0f, r * 2.0f);
    SolidBrush cut(cutout);
    g.FillEllipse(&cut, cx - r * 0.56f, cy - r * 0.34f, r * 1.12f, r * 0.90f);
    PointF earL[3] = {PointF(cx - r * 0.48f, cy - r * 0.16f), PointF(cx - r * 0.46f, cy - r * 0.62f), PointF(cx - r * 0.14f, cy - r * 0.36f)};
    PointF earR[3] = {PointF(cx + r * 0.48f, cy - r * 0.16f), PointF(cx + r * 0.46f, cy - r * 0.62f), PointF(cx + r * 0.14f, cy - r * 0.36f)};
    g.FillPolygon(&cut, earL, 3);
    g.FillPolygon(&cut, earR, 3);
    g.FillRectangle(&cut, cx - r * 0.24f, cy + r * 0.42f, r * 0.48f, r * 0.56f);
}

static void NavIcon(Graphics& g, REAL cx, REAL cy, REAL r, const Pen& p, int kind) {
    if (kind == 0) { // Home / Play
        PointF roof[3] = {PointF(cx - r, cy - r * 0.05f), PointF(cx, cy - r * 0.95f), PointF(cx + r, cy - r * 0.05f)};
        g.DrawLines(&p, roof, 3);
        g.DrawRectangle(&p, cx - r * 0.65f, cy - r * 0.05f, r * 1.30f, r * 0.95f);
    } else if (kind == 1) { // Saves
        g.DrawRectangle(&p, cx - r * 0.72f, cy - r * 0.85f, r * 1.44f, r * 1.70f);
        g.DrawLine(&p, cx - r * 0.38f, cy - r * 0.30f, cx + r * 0.38f, cy - r * 0.30f);
        g.DrawLine(&p, cx - r * 0.38f, cy + r * 0.15f, cx + r * 0.38f, cy + r * 0.15f);
    } else if (kind == 2) { // Mods
        REAL s = r * 0.72f;
        g.DrawRectangle(&p, cx - r * 0.88f, cy - r * 0.88f, s, s);
        g.DrawRectangle(&p, cx + r * 0.16f, cy - r * 0.88f, s, s);
        g.DrawRectangle(&p, cx - r * 0.88f, cy + r * 0.16f, s, s);
        g.DrawRectangle(&p, cx + r * 0.16f, cy + r * 0.16f, s, s);
    } else if (kind == 3) { // System
        g.DrawRectangle(&p, cx - r * 0.62f, cy - r * 0.62f, r * 1.24f, r * 1.24f);
        g.DrawLine(&p, cx - r, cy - r * 0.25f, cx - r * 0.62f, cy - r * 0.25f);
        g.DrawLine(&p, cx - r, cy + r * 0.25f, cx - r * 0.62f, cy + r * 0.25f);
        g.DrawLine(&p, cx + r * 0.62f, cy - r * 0.25f, cx + r, cy - r * 0.25f);
        g.DrawLine(&p, cx + r * 0.62f, cy + r * 0.25f, cx + r, cy + r * 0.25f);
    } else if (kind == 4) { // Settings (sliders)
        g.DrawLine(&p, cx - r * 0.85f, cy - r * 0.45f, cx + r * 0.85f, cy - r * 0.45f);
        g.DrawLine(&p, cx - r * 0.85f, cy + r * 0.45f, cx + r * 0.85f, cy + r * 0.45f);
        g.DrawEllipse(&p, cx - r * 0.45f, cy - r * 0.72f, r * 0.54f, r * 0.54f);
        g.DrawEllipse(&p, cx - r * 0.05f, cy + r * 0.18f, r * 0.54f, r * 0.54f);
    } else if (kind == 5) { // Display
        g.DrawRectangle(&p, cx - r * 0.90f, cy - r * 0.68f, r * 1.80f, r * 1.15f);
        g.DrawLine(&p, cx - r * 0.40f, cy + r * 0.78f, cx + r * 0.40f, cy + r * 0.78f);
        g.DrawLine(&p, cx, cy + r * 0.47f, cx, cy + r * 0.78f);
    } else if (kind == 6) { // Controls
        g.DrawRectangle(&p, cx - r * 0.92f, cy - r * 0.56f, r * 1.84f, r * 1.12f);
        g.DrawLine(&p, cx - r * 0.52f, cy, cx - r * 0.12f, cy);
        g.DrawLine(&p, cx - r * 0.32f, cy - r * 0.20f, cx - r * 0.32f, cy + r * 0.20f);
        g.DrawEllipse(&p, cx + r * 0.26f, cy - r * 0.15f, r * 0.30f, r * 0.30f);
    } else if (kind == 7) { // Co-op
        g.DrawEllipse(&p, cx - r * 0.78f, cy - r * 0.62f, r * 0.66f, r * 0.66f);
        g.DrawEllipse(&p, cx + r * 0.12f, cy - r * 0.62f, r * 0.66f, r * 0.66f);
        g.DrawArc(&p, cx - r * 0.92f, cy + r * 0.16f, r * 0.96f, r * 0.90f, 190.0f, 160.0f);
        g.DrawArc(&p, cx - r * 0.04f, cy + r * 0.16f, r * 0.96f, r * 0.90f, 190.0f, 160.0f);
    } else if (kind == 8) { // Update
        g.DrawLine(&p, cx, cy - r * 0.80f, cx, cy + r * 0.35f);
        g.DrawLine(&p, cx - r * 0.42f, cy - r * 0.05f, cx, cy + r * 0.35f);
        g.DrawLine(&p, cx + r * 0.42f, cy - r * 0.05f, cx, cy + r * 0.35f);
        g.DrawLine(&p, cx - r * 0.72f, cy + r * 0.72f, cx + r * 0.72f, cy + r * 0.72f);
    } else { // Support / Heart
        g.DrawArc(&p, cx - r * 0.82f, cy - r * 0.62f, r * 0.82f, r * 0.82f, 175.0f, 190.0f);
        g.DrawArc(&p, cx, cy - r * 0.62f, r * 0.82f, r * 0.82f, 175.0f, 190.0f);
        g.DrawLine(&p, cx - r * 0.78f, cy - r * 0.08f, cx, cy + r * 0.82f);
        g.DrawLine(&p, cx + r * 0.78f, cy - r * 0.08f, cx, cy + r * 0.82f);
    }
}

static void GearIcon(Graphics& g, REAL cx, REAL cy, REAL r, const Pen& p) {
    g.DrawEllipse(&p, cx - r * 0.45f, cy - r * 0.45f, r * 0.90f, r * 0.90f);
    for (int i = 0; i < 8; ++i) {
        REAL a = i * 0.78539816f;
        g.DrawLine(&p, cx + cosf(a) * r * 0.62f, cy + sinf(a) * r * 0.62f,
                   cx + cosf(a) * r * 0.96f, cy + sinf(a) * r * 0.96f);
    }
}

static void DrawModIconBadge(Graphics& g, REAL x, REAL y, REAL sz, REAL r, Color cTop, Color cBot, int iconKind) {
    LinearGradientBrush bg(PointF(x, y), PointF(x, y + sz), cTop, cBot);
    FillRound(g, x, y, sz, sz, r, bg);
    Pen rim(Color(60, 255, 255, 255), 1.0f);
    StrokeRound(g, x, y, sz, sz, r, rim);

    REAL cx = x + sz * 0.5f, cy = y + sz * 0.5f, ir = sz * 0.28f;
    REAL sw = std::max(1.5f, sz * 0.055f);
    Pen ip(Color(255, 255, 255, 255), sw);
    ip.SetLineCap(LineCapRound, LineCapRound, DashCapFlat);
    ip.SetLineJoin(LineJoinRound);
    SolidBrush wb(Color(255, 255, 255, 255));

    if (iconKind == 0) { // Police Shield (Florinida FR)
        PointF sh[6] = {
            PointF(cx, cy - ir * 0.96f),
            PointF(cx + ir * 0.78f, cy - ir * 0.60f),
            PointF(cx + ir * 0.70f, cy + ir * 0.16f),
            PointF(cx, cy + ir * 0.96f),
            PointF(cx - ir * 0.70f, cy + ir * 0.16f),
            PointF(cx - ir * 0.78f, cy - ir * 0.60f)
        };
        g.DrawPolygon(&ip, sh, 6);
        StarIcon(g, cx, cy - ir * 0.04f, ir * 0.34f, wb);
    } else if (iconKind == 1) { // Siren / Lightbar (VIbrantFR)
        g.DrawArc(&ip, cx - ir * 0.58f, cy - ir * 0.32f, ir * 1.16f, ir * 1.16f, 180.0f, 180.0f);
        g.DrawLine(&ip, cx - ir * 0.80f, cy + ir * 0.52f, cx + ir * 0.80f, cy + ir * 0.52f);
        g.DrawLine(&ip, cx, cy - ir * 0.92f, cx, cy - ir * 0.62f);
        g.DrawLine(&ip, cx - ir * 0.76f, cy - ir * 0.62f, cx - ir * 0.54f, cy - ir * 0.38f);
        g.DrawLine(&ip, cx + ir * 0.76f, cy - ir * 0.62f, cx + ir * 0.54f, cy - ir * 0.38f);
    } else if (iconKind == 2) { // House (homestead)
        PointF roof[3] = {PointF(cx - ir * 0.90f, cy - ir * 0.06f), PointF(cx, cy - ir * 0.86f), PointF(cx + ir * 0.90f, cy - ir * 0.06f)};
        g.DrawLines(&ip, roof, 3);
        g.DrawRectangle(&ip, cx - ir * 0.62f, cy - ir * 0.06f, ir * 1.24f, ir * 0.86f);
        g.DrawRectangle(&ip, cx - ir * 0.20f, cy + ir * 0.32f, ir * 0.40f, ir * 0.48f);
    } else if (iconKind == 3) { // Car (@VehiclesMod)
        PointF top[4] = {
            PointF(cx - ir * 0.58f, cy - ir * 0.02f),
            PointF(cx - ir * 0.36f, cy - ir * 0.56f),
            PointF(cx + ir * 0.36f, cy - ir * 0.56f),
            PointF(cx + ir * 0.58f, cy - ir * 0.02f)
        };
        g.DrawLines(&ip, top, 4);
        StrokeRound(g, cx - ir * 0.86f, cy - ir * 0.02f, ir * 1.72f, ir * 0.56f, ir * 0.20f, ip);
        g.FillEllipse(&wb, cx - ir * 0.62f, cy + ir * 0.40f, ir * 0.34f, ir * 0.34f);
        g.FillEllipse(&wb, cx + ir * 0.28f, cy + ir * 0.40f, ir * 0.34f, ir * 0.34f);
    } else if (iconKind == 4) { // Sliders / Menu (KozmosMenu)
        REAL ys[3] = {cy - ir * 0.56f, cy, cy + ir * 0.56f};
        REAL kx[3] = {cx - ir * 0.28f, cx + ir * 0.32f, cx - ir * 0.10f};
        for (int i = 0; i < 3; ++i) {
            g.DrawLine(&ip, cx - ir * 0.78f, ys[i], cx + ir * 0.78f, ys[i]);
            g.FillEllipse(&wb, kx[i] - ir * 0.20f, ys[i] - ir * 0.20f, ir * 0.40f, ir * 0.40f);
        }
    } else if (iconKind == 5) { // Keyboard (KozmosKeys)
        StrokeRound(g, cx - ir * 0.90f, cy - ir * 0.54f, ir * 1.80f, ir * 1.08f, ir * 0.22f, ip);
        for (int k = 0; k < 4; ++k) {
            REAL kx = cx - ir * 0.56f + k * ir * 0.37f;
            g.FillEllipse(&wb, kx - sw * 0.55f, cy - ir * 0.22f, sw * 1.1f, sw * 1.1f);
        }
        g.DrawLine(&ip, cx - ir * 0.42f, cy + ir * 0.22f, cx + ir * 0.42f, cy + ir * 0.22f);
    } else if (iconKind == 6) { // Music Note (KozmosSpotify)
        g.DrawLine(&ip, cx - ir * 0.22f, cy + ir * 0.42f, cx - ir * 0.22f, cy - ir * 0.56f);
        g.DrawLine(&ip, cx + ir * 0.58f, cy + ir * 0.26f, cx + ir * 0.58f, cy - ir * 0.74f);
        g.DrawLine(&ip, cx - ir * 0.22f, cy - ir * 0.56f, cx + ir * 0.58f, cy - ir * 0.74f);
        g.FillEllipse(&wb, cx - ir * 0.62f, cy + ir * 0.26f, ir * 0.46f, ir * 0.36f);
        g.FillEllipse(&wb, cx + ir * 0.18f, cy + ir * 0.10f, ir * 0.46f, ir * 0.36f);
    } else if (iconKind == 7) { // Co-op People (KozmosCoop)
        g.DrawEllipse(&ip, cx - ir * 0.68f, cy - ir * 0.62f, ir * 0.58f, ir * 0.58f);
        g.DrawEllipse(&ip, cx + ir * 0.10f, cy - ir * 0.62f, ir * 0.58f, ir * 0.58f);
        g.DrawArc(&ip, cx - ir * 0.88f, cy + ir * 0.12f, ir * 0.96f, ir * 0.96f, 195.0f, 150.0f);
        g.DrawArc(&ip, cx - ir * 0.08f, cy + ir * 0.12f, ir * 0.96f, ir * 0.96f, 195.0f, 150.0f);
    } else { // Lightning Bolt (default mod)
        PointF bt[6] = {
            PointF(cx + ir * 0.16f, cy - ir * 0.92f),
            PointF(cx - ir * 0.58f, cy + ir * 0.06f),
            PointF(cx - ir * 0.02f, cy + ir * 0.06f),
            PointF(cx - ir * 0.18f, cy + ir * 0.92f),
            PointF(cx + ir * 0.58f, cy - ir * 0.06f),
            PointF(cx + ir * 0.02f, cy - ir * 0.06f)
        };
        g.FillPolygon(&wb, bt, 6);
    }
}

}  // namespace ui
