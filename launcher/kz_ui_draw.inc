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
static const Color kText(255, 246, 248, 252);
static const Color kSub(255, 198, 206, 220);
static const Color kDim(255, 148, 158, 176);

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

static PrivateFontCollection* g_pfcBody = nullptr;
static PrivateFontCollection* g_pfcDisp = nullptr;
static PrivateFontCollection* g_pfcCta = nullptr;
static FontFamily* g_ffBody = nullptr;
static FontFamily* g_ffDisp = nullptr;
static FontFamily* g_ffCta = nullptr;
static FontFamily* g_ffSysDisp = nullptr;
static FontFamily* g_ffSysBody = nullptr;
static FontFamily* g_ffZh = nullptr;
static INT g_bodyStyle = FontStyleRegular;
static INT g_dispStyle = FontStyleBold;
static INT g_ctaStyle = FontStyleBoldItalic;

static bool LoadResFontInto(PrivateFontCollection* pfc, UINT resId) {
    HRSRC hr = FindResourceW(nullptr, MAKEINTRESOURCEW(resId), RT_RCDATA);
    if (!hr) return false;
    DWORD sz = SizeofResource(nullptr, hr);
    HGLOBAL hg = LoadResource(nullptr, hr);
    if (!hg || sz == 0) return false;
    const void* ptr = LockResource(hg);
    if (!ptr) return false;
    return pfc->AddMemoryFont(ptr, static_cast<INT>(sz)) == Ok;
}

static void InitEmbeddedFonts() {
    if (!g_ffSysDisp) {
        FontFamily* f = new FontFamily(L"Segoe UI Semibold");
        if (f->GetLastStatus() == Ok && f->IsAvailable()) g_ffSysDisp = f;
        else { delete f; g_ffSysDisp = new FontFamily(L"Segoe UI"); }
    }
    if (!g_ffSysBody) g_ffSysBody = new FontFamily(L"Segoe UI");
    if (!g_ffZh) {
        FontFamily* f = new FontFamily(L"Microsoft YaHei UI");
        if (f->GetLastStatus() == Ok && f->IsAvailable()) g_ffZh = f;
        else delete f;
    }
    if (!g_pfcBody) {
        g_pfcBody = new PrivateFontCollection();
        if (LoadResFontInto(g_pfcBody, 210)) {
            INT cnt = g_pfcBody->GetFamilyCount();
            if (cnt > 0) {
                std::vector<FontFamily> fams(static_cast<size_t>(cnt));
                INT found = 0;
                if (g_pfcBody->GetFamilies(cnt, fams.data(), &found) == Ok && found > 0) {
                    g_ffBody = fams[0].Clone();
                    if (g_ffBody->IsStyleAvailable(FontStyleRegular)) g_bodyStyle = FontStyleRegular;
                    else if (g_ffBody->IsStyleAvailable(FontStyleBold)) g_bodyStyle = FontStyleBold;
                    else g_bodyStyle = FontStyleRegular;
                }
            }
        }
    }
    if (!g_pfcDisp) {
        g_pfcDisp = new PrivateFontCollection();
        if (LoadResFontInto(g_pfcDisp, 211)) {
            INT cnt = g_pfcDisp->GetFamilyCount();
            if (cnt > 0) {
                std::vector<FontFamily> fams(static_cast<size_t>(cnt));
                INT found = 0;
                if (g_pfcDisp->GetFamilies(cnt, fams.data(), &found) == Ok && found > 0) {
                    g_ffDisp = fams[0].Clone();
                    if (g_ffDisp->IsStyleAvailable(FontStyleBold)) g_dispStyle = FontStyleBold;
                    else if (g_ffDisp->IsStyleAvailable(FontStyleRegular)) g_dispStyle = FontStyleRegular;
                    else g_dispStyle = FontStyleBold;
                }
            }
        }
    }
    if (!g_pfcCta) {
        g_pfcCta = new PrivateFontCollection();
        if (LoadResFontInto(g_pfcCta, 212)) {
            INT cnt = g_pfcCta->GetFamilyCount();
            if (cnt > 0) {
                std::vector<FontFamily> fams(static_cast<size_t>(cnt));
                INT found = 0;
                if (g_pfcCta->GetFamilies(cnt, fams.data(), &found) == Ok && found > 0) {
                    g_ffCta = fams[0].Clone();
                    if (g_ffCta->IsStyleAvailable(FontStyleBoldItalic)) g_ctaStyle = FontStyleBoldItalic;
                    else if (g_ffCta->IsStyleAvailable(FontStyleItalic)) g_ctaStyle = FontStyleItalic;
                    else if (g_ffCta->IsStyleAvailable(FontStyleBold)) g_ctaStyle = FontStyleBold;
                    else g_ctaStyle = FontStyleRegular;
                }
            }
        }
    }
}

static void ShutdownEmbeddedFonts() {
    delete g_ffBody; g_ffBody = nullptr;
    delete g_ffDisp; g_ffDisp = nullptr;
    delete g_ffCta; g_ffCta = nullptr;
    delete g_ffSysDisp; g_ffSysDisp = nullptr;
    delete g_ffSysBody; g_ffSysBody = nullptr;
    delete g_ffZh; g_ffZh = nullptr;
    delete g_pfcBody; g_pfcBody = nullptr;
    delete g_pfcDisp; g_pfcDisp = nullptr;
    delete g_pfcCta; g_pfcCta = nullptr;
}

static const FontFamily* DisplayFF() {
    if (kzl::g_lang == kzl::L_ZH && g_ffZh) return g_ffZh;
    if (g_ffDisp && g_ffDisp->GetLastStatus() == Ok) return g_ffDisp;
    return g_ffSysDisp ? g_ffSysDisp : FontFamily::GenericSansSerif();
}
static INT DisplayStyle() {
    if (kzl::g_lang == kzl::L_ZH) return FontStyleBold;
    if (g_ffDisp && g_ffDisp->GetLastStatus() == Ok) return g_dispStyle;
    return FontStyleBold;
}
static const FontFamily* BodyFF() {
    if (kzl::g_lang == kzl::L_ZH && g_ffZh) return g_ffZh;
    if (g_ffBody && g_ffBody->GetLastStatus() == Ok) return g_ffBody;
    return g_ffSysBody ? g_ffSysBody : FontFamily::GenericSansSerif();
}
static INT BodyStyle() {
    if (kzl::g_lang == kzl::L_ZH) return FontStyleBold;
    if (g_ffBody && g_ffBody->GetLastStatus() == Ok) return g_bodyStyle;
    return FontStyleBold;
}
static const FontFamily* CtaFF() {
    if (kzl::g_lang == kzl::L_ZH && g_ffZh) return g_ffZh;
    if (g_ffCta && g_ffCta->GetLastStatus() == Ok) return g_ffCta;
    return DisplayFF();
}
static INT CtaStyle() {
    if (kzl::g_lang == kzl::L_ZH) return FontStyleBold;
    if (g_ffCta && g_ffCta->GetLastStatus() == Ok) return g_ctaStyle;
    return FontStyleBoldItalic;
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
    Font f(DisplayFF(), std::max(9.6f, 10.0f * s), DisplayStyle(), UnitPoint);
    REAL w = TextW(g, t, f) + 18.0f * s, h = 26.0f * s;
    SolidBrush bg(Color(255, 30, 35, 46));
    Pen bd(Color(255, 58, 66, 84), 1.0f);
    FillRound(g, x, yMid - h * 0.5f, w, h, 6.0f * s, bg);
    StrokeRound(g, x, yMid - h * 0.5f, w, h, 6.0f * s, bd);
    Pen topHi(Color(28, 255, 255, 255), 1.0f);
    g.DrawLine(&topHi, x + 5.0f * s, yMid - h * 0.5f + 1.0f, x + w - 5.0f * s, yMid - h * 0.5f + 1.0f);
    SolidBrush tb(Color(255, 236, 240, 246));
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

static void DownloadIcon(Graphics& g, REAL cx, REAL cy, REAL r, const Pen& p) {
    g.DrawLine(&p, cx, cy - r * 0.85f, cx, cy + r * 0.25f);
    g.DrawLine(&p, cx - r * 0.45f, cy - r * 0.16f, cx, cy + r * 0.28f);
    g.DrawLine(&p, cx + r * 0.45f, cy - r * 0.16f, cx, cy + r * 0.28f);
    PointF tray[4] = {
        PointF(cx - r * 0.82f, cy + r * 0.42f),
        PointF(cx - r * 0.82f, cy + r * 0.78f),
        PointF(cx + r * 0.82f, cy + r * 0.78f),
        PointF(cx + r * 0.82f, cy + r * 0.42f)
    };
    g.DrawLines(&p, tray, 4);
}
static void CubeIcon(Graphics& g, REAL cx, REAL cy, REAL r, const Pen& p) {
    PointF hex[6];
    for (int i = 0; i < 6; ++i) {
        REAL a = -1.5707963f + i * 1.0471975f;
        hex[i] = PointF(cx + cosf(a) * r, cy + sinf(a) * r);
    }
    g.DrawPolygon(&p, hex, 6);
    g.DrawLine(&p, cx, cy, hex[1].X, hex[1].Y);
    g.DrawLine(&p, cx, cy, hex[3].X, hex[3].Y);
    g.DrawLine(&p, cx, cy, hex[5].X, hex[5].Y);
}

static void WinCtrlBtn(Graphics& g, int id, REAL x, REAL y, REAL w, REAL h, int kind, REAL s, bool closeDanger = false) {
    float hv = g_animUi.GetHover(id);
    bool hov = (g_hoverId == id || hv > 0.1f);
    SolidBrush baseBg(closeDanger
        ? Color(static_cast<BYTE>(26 + 210 * hv), static_cast<BYTE>(30 + 178 * hv), static_cast<BYTE>(38 + 20 * hv), static_cast<BYTE>(50 + 20 * hv))
        : Color(static_cast<BYTE>(18 + 200 * hv), 34, 39, 51));
    Pen baseBd(closeDanger && hv > 0.1f
        ? Color(static_cast<BYTE>(180 * hv), 232, 82, 94)
        : Color(static_cast<BYTE>(40 + 60 * hv), 68, 78, 98), 1.0f);
    FillRound(g, x, y, w, h, 7.0f * s, baseBg);
    StrokeRound(g, x, y, w, h, 7.0f * s, baseBd);
    Pen ip(hov ? Color(255, 255, 255, 255) : Color(255, 198, 206, 220), 1.65f * s);
    ip.SetLineCap(LineCapRound, LineCapRound, DashCapFlat);
    WinCtrlIcon(g, x + w * 0.5f, y + h * 0.5f, 5.2f * s, ip, kind);
    g_hitZones.push_back({id, RectF(x, y, w, h)});
}

// Studio-grade primary CTA with drop shadow, ambient hover glow, top bevel & press feel
static void PrimaryBtn(Graphics& g, int id, REAL x, REAL y, REAL w, REAL h, const std::wstring& label, REAL s, bool play = false, bool enabled = true) {
    float hv = enabled ? g_animUi.GetHover(id) : 0.0f;
    bool prs = enabled && g_pressedId == id;
    REAL py = prs ? (y + 1.0f * s) : y;
    REAL rad = 9.5f * s;
    if (enabled) {
        const AccentTheme& th = Theme();
        // Soft drop shadow + subtle hover glow
        SolidBrush sh1(Color(76, 0, 0, 0));
        FillRound(g, x, py + 3.0f * s, w, h, rad, sh1);
        if (hv > 0.02f && !prs) {
            SolidBrush glow(A(th.top, static_cast<int>(46 * hv)));
            FillRound(g, x - 3.0f * s, py - 2.0f * s, w + 6.0f * s, h + 5.0f * s, rad + 2.5f * s, glow);
        }
        if (prs) {
            SolidBrush fill(Color(255,
                static_cast<BYTE>(std::max(0, static_cast<int>(th.bot.GetR()) - 16)),
                static_cast<BYTE>(std::max(0, static_cast<int>(th.bot.GetG()) - 12)),
                static_cast<BYTE>(std::max(0, static_cast<int>(th.bot.GetB()) - 8))));
            FillRound(g, x, py, w, h, rad, fill);
        } else {
            Color cTop(255,
                       static_cast<BYTE>(std::min(255.0f, th.top.GetR() + 18.0f * hv)),
                       static_cast<BYTE>(std::min(255.0f, th.top.GetG() + 20.0f * hv)),
                       static_cast<BYTE>(std::min(255.0f, th.top.GetB() + 16.0f * hv)));
            Color cBot(255,
                       static_cast<BYTE>(std::min(255.0f, th.bot.GetR() + 12.0f * hv)),
                       static_cast<BYTE>(std::min(255.0f, th.bot.GetG() + 12.0f * hv)),
                       static_cast<BYTE>(std::min(255.0f, th.bot.GetB() + 8.0f * hv)));
            LinearGradientBrush grad(PointF(x, py), PointF(x, py + h), cTop, cBot);
            FillRound(g, x, py, w, h, rad, grad);
        }
        if (w > rad * 2.0f) {
            Pen topHi(Color(prs ? 36 : 92, 255, 255, 255), 1.0f);
            g.DrawLine(&topHi, x + rad, py + 1.0f, x + w - rad, py + 1.0f);
        }
        Pen rim(A(th.rim, static_cast<int>(120 + 60 * hv)), 1.0f);
        StrokeRound(g, x, py, w, h, rad, rim);
    } else {
        SolidBrush b(Color(255, 28, 32, 42));
        FillRound(g, x, py, w, h, rad, b);
        Pen rim(Color(255, 44, 50, 64), 1.0f);
        StrokeRound(g, x, py, w, h, rad, rim);
    }
    Font f(DisplayFF(), 11.8f * s, DisplayStyle(), UnitPoint);
    SolidBrush tb(enabled ? Color(255, 255, 255, 255) : Color(255, 108, 116, 132));
    REAL tw = TextW(g, label, f);
    REAL iconW = play ? 19.0f * s : 0.0f;
    REAL tx = x + (w - tw - iconW) * 0.5f + iconW;
    REAL ty = py + (h - f.GetHeight(&g)) * 0.5f - 0.5f;
    if (play) PlayIcon(g, tx - 12.0f * s, py + h * 0.5f, 8.2f * s, tb);
    Text(g, label, f, tx, ty, tb);
    if (enabled) g_hitZones.push_back({id, RectF(x, y, w, h)});
}

// Unified commanding split Play CTA (left main action + right dropdown chevron cap)
static void SplitPlayBtn(Graphics& g, int mainId, int dropId, REAL x, REAL y, REAL mainW, REAL dropW, REAL h,
                         const std::wstring& label, REAL s, bool /*menuOpen*/) {
    float hvL = g_animUi.GetHover(mainId);
    float hvR = g_animUi.GetHover(dropId);
    float menuT = kzfx::Clamp01(g_animUi.playMenuAnim);
    float hvMax = std::max(hvL, std::max(hvR, menuT * 0.65f));
    bool prsL = (g_pressedId == mainId);
    bool prsR = (g_pressedId == dropId);
    REAL py = (prsL || prsR) ? (y + 1.0f * s) : y;
    REAL totalW = mainW + dropW;
    REAL rad = 10.0f * s;
    const AccentTheme& th = Theme();

    // Ambient shadow & warm glow
    SolidBrush sh1(Color(88, 0, 0, 0));
    FillRound(g, x, py + 4.0f * s, totalW, h, rad, sh1);
    if (hvMax > 0.02f) {
        SolidBrush glow(A(th.top, static_cast<int>(58 * hvMax)));
        FillRound(g, x - 3.5f * s, py - 2.5f * s, totalW + 7.0f * s, h + 6.0f * s, rad + 3.0f * s, glow);
    }

    // Clip unified rounded silhouette
    GraphicsPath clip;
    RoundPath(clip, x, py, totalW, h, rad);
    GraphicsState st = g.Save();
    g.SetClip(&clip);

    // Left main half
    Color lTop(255,
               static_cast<BYTE>(std::min(255.0f, std::max(0.0f, th.top.GetR() + 20.0f * hvL - (prsL ? 18.0f : 0.0f)))),
               static_cast<BYTE>(std::min(255.0f, std::max(0.0f, th.top.GetG() + 20.0f * hvL - (prsL ? 14.0f : 0.0f)))),
               static_cast<BYTE>(std::min(255.0f, std::max(0.0f, th.top.GetB() + 14.0f * hvL - (prsL ? 10.0f : 0.0f)))));
    Color lBot(255,
               static_cast<BYTE>(std::min(255.0f, std::max(0.0f, th.bot.GetR() + 12.0f * hvL - (prsL ? 18.0f : 0.0f)))),
               static_cast<BYTE>(std::min(255.0f, std::max(0.0f, th.bot.GetG() + 12.0f * hvL - (prsL ? 14.0f : 0.0f)))),
               static_cast<BYTE>(std::min(255.0f, std::max(0.0f, th.bot.GetB() + 8.0f * hvL - (prsL ? 10.0f : 0.0f)))));
    LinearGradientBrush lg(PointF(x, py), PointF(x, py + h), lTop, lBot);
    g.FillRectangle(&lg, x, py, mainW, h);

    // Right dropdown cap half (slightly deeper tonal shift, animated with playMenuAnim)
    float rBoost = std::max(hvR, menuT);
    Color rTop(255,
               static_cast<BYTE>(std::min(255.0f, std::max(0.0f, th.top.GetR() - 12.0f + 28.0f * rBoost - (prsR ? 18.0f : 0.0f)))),
               static_cast<BYTE>(std::min(255.0f, std::max(0.0f, th.top.GetG() - 10.0f + 24.0f * rBoost - (prsR ? 14.0f : 0.0f)))),
               static_cast<BYTE>(std::min(255.0f, std::max(0.0f, th.top.GetB() - 8.0f + 16.0f * rBoost - (prsR ? 10.0f : 0.0f)))));
    Color rBot(255,
               static_cast<BYTE>(std::min(255.0f, std::max(0.0f, th.bot.GetR() - 16.0f + 22.0f * rBoost - (prsR ? 18.0f : 0.0f)))),
               static_cast<BYTE>(std::min(255.0f, std::max(0.0f, th.bot.GetG() - 14.0f + 18.0f * rBoost - (prsR ? 14.0f : 0.0f)))),
               static_cast<BYTE>(std::min(255.0f, std::max(0.0f, th.bot.GetB() - 10.0f + 12.0f * rBoost - (prsR ? 10.0f : 0.0f)))));
    LinearGradientBrush rg(PointF(x + mainW, py), PointF(x + mainW, py + h), rTop, rBot);
    g.FillRectangle(&rg, x + mainW, py, dropW, h);

    // Subtle crisp vertical divider
    SolidBrush div(Color(76, 255, 255, 255));
    g.FillRectangle(&div, x + mainW - 0.5f, py + 9.0f * s, 1.0f, h - 18.0f * s);

    // Top inner specular highlight
    Pen topHi(Color(102, 255, 255, 255), 1.0f);
    g.DrawLine(&topHi, x + rad, py + 1.0f, x + totalW - rad, py + 1.0f);
    g.Restore(st);

    Pen rim(A(th.rim, static_cast<int>(130 + 70 * hvMax)), 1.0f);
    StrokeRound(g, x, py, totalW, h, rad, rim);

    Font f(CtaFF(), 14.5f * s, CtaStyle(), UnitPoint);
    std::wstring uLbl = Upper(label);
    SolidBrush wb(Color(255, 255, 255, 255));
    REAL tw = TextW(g, uLbl, f);
    REAL iconW = 22.0f * s;
    REAL tx = x + (mainW - tw - iconW) * 0.5f + iconW;
    REAL ty = py + (h - f.GetHeight(&g)) * 0.5f - 0.5f;
    PlayIcon(g, tx - 14.0f * s, py + h * 0.5f, 9.2f * s, wb);
    Text(g, uLbl, f, tx, ty, wb);

    // Chevron icon (smoothly flips from down to up with playMenuAnim)
    Pen chp(Color(255, 255, 255, 255), 1.9f * s);
    chp.SetLineCap(LineCapRound, LineCapRound, DashCapFlat);
    chp.SetLineJoin(LineJoinRound);
    REAL ccx = x + mainW + dropW * 0.5f, ccy = py + h * 0.5f, cr = 5.0f * s;
    float flip = kzfx::EaseInOutCubic(menuT);
    REAL sideY = kzfx::Lerp(ccy - cr * 0.42f, ccy + cr * 0.45f, flip);
    REAL midY = kzfx::Lerp(ccy + cr * 0.50f, ccy - cr * 0.48f, flip);
    PointF chev[3] = {
        PointF(ccx - cr, sideY),
        PointF(ccx, midY),
        PointF(ccx + cr, sideY)
    };
    g.DrawLines(&chp, chev, 3);

    g_hitZones.push_back({mainId, RectF(x, y, mainW, h)});
    g_hitZones.push_back({dropId, RectF(x + mainW, y, dropW, h)});
}

// Elevated matte obsidian secondary button with top bevel
static void GhostBtn(Graphics& g, int id, REAL x, REAL y, REAL w, REAL h, const std::wstring& label, REAL s, bool danger = false, bool dot = false) {
    float hv = g_animUi.GetHover(id);
    bool prs = g_pressedId == id;
    REAL py = prs ? (y + 1.0f * s) : y;
    REAL rad = 9.0f * s;
    Color bgTop = danger
        ? (prs ? Color(255, 28, 16, 20) : Color(255, static_cast<BYTE>(38 + 16 * hv), static_cast<BYTE>(24 + 6 * hv), static_cast<BYTE>(28 + 6 * hv)))
        : (prs ? Color(255, 21, 24, 32) : Color(255, static_cast<BYTE>(31 + 14 * hv), static_cast<BYTE>(36 + 15 * hv), static_cast<BYTE>(47 + 19 * hv)));
    Color bgBot = danger
        ? Color(255, static_cast<BYTE>(28 + 10 * hv), 18, 21)
        : Color(255, static_cast<BYTE>(23 + 10 * hv), static_cast<BYTE>(27 + 11 * hv), static_cast<BYTE>(36 + 14 * hv));
    Color bdC = danger
        ? Color(255, static_cast<BYTE>(94 + 44 * hv), static_cast<BYTE>(42 + 12 * hv), static_cast<BYTE>(50 + 12 * hv))
        : Color(255, static_cast<BYTE>(54 + 28 * hv), static_cast<BYTE>(62 + 30 * hv), static_cast<BYTE>(79 + 34 * hv));
    LinearGradientBrush bg(PointF(x, py), PointF(x, py + h), bgTop, bgBot);
    Pen bd(bdC, 1.0f);
    FillRound(g, x, py, w, h, rad, bg);
    if (w > rad * 2.0f) {
        Pen topHi(Color(static_cast<BYTE>(28 + 20 * hv), 255, 255, 255), 1.0f);
        g.DrawLine(&topHi, x + rad, py + 1.0f, x + w - rad, py + 1.0f);
    }
    StrokeRound(g, x, py, w, h, rad, bd);
    Font f(DisplayFF(), 10.8f * s, DisplayStyle(), UnitPoint);
    SolidBrush tb(danger ? Color(255, 246, 150, 158) : Color(255, 238, 242, 248));
    REAL tw = TextW(g, label, f);
    Text(g, label, f, x + (w - tw) * 0.5f, py + (h - f.GetHeight(&g)) * 0.5f - 0.5f, tb);
    if (dot) {
        SolidBrush d(kGold);
        g.FillEllipse(&d, x + w - 13.0f * s, py + 7.0f * s, 6.5f * s, 6.5f * s);
    }
    g_hitZones.push_back({id, RectF(x, y, w, h)});
}

// Authentic Discord Blurple button
static void DiscordBtn(Graphics& g, int id, REAL x, REAL y, REAL w, REAL h, const std::wstring& label, REAL s) {
    float hv = g_animUi.GetHover(id);
    bool prs = g_pressedId == id;
    REAL py = prs ? (y + 1.0f * s) : y;
    REAL rad = 8.5f * s;
    Color bgC = prs ? Color(255, 71, 82, 196)
                    : Color(255,
                            static_cast<BYTE>(std::min(255.0f, 88.0f + 16.0f * hv)),
                            static_cast<BYTE>(std::min(255.0f, 101.0f + 16.0f * hv)),
                            static_cast<BYTE>(std::min(255.0f, 242.0f + 13.0f * hv)));
    Color bdC = Color(255,
                      static_cast<BYTE>(std::min(255.0f, 118.0f + 22.0f * hv)),
                      static_cast<BYTE>(std::min(255.0f, 130.0f + 22.0f * hv)),
                      255);
    SolidBrush bg(bgC);
    Pen bd(bdC, 1.0f);
    FillRound(g, x, py, w, h, rad, bg);
    StrokeRound(g, x, py, w, h, rad, bd);

    Font f(DisplayFF(), 10.4f * s, DisplayStyle(), UnitPoint);
    REAL tw = TextW(g, label, f);
    REAL iconSz = 13.5f * s, gap = 7.0f * s;
    REAL totalW = iconSz * 1.24f + gap + tw;
    REAL sx = x + (w - totalW) * 0.5f;
    kzfx::DrawDiscordIcon(g, sx + iconSz * 0.62f, py + h * 0.5f, iconSz,
                          Color(255, 255, 255, 255), bgC);
    SolidBrush tb(Color(255, 255, 255, 255));
    Text(g, label, f, sx + iconSz * 1.24f + gap, py + (h - f.GetHeight(&g)) * 0.5f - 0.5f, tb);
    g_hitZones.push_back({id, RectF(x, y, w, h)});
}

// Authentic YouTube Red button matching DiscordBtn geometry
static void YouTubeBtn(Graphics& g, int id, REAL x, REAL y, REAL w, REAL h, const std::wstring& label, REAL s) {
    float hv = g_animUi.GetHover(id);
    bool prs = g_pressedId == id;
    REAL py = prs ? (y + 1.0f * s) : y;
    REAL rad = 8.5f * s;
    Color bgC = prs ? Color(255, 184, 24, 32)
                    : Color(255,
                            static_cast<BYTE>(std::min(255.0f, 224.0f + 18.0f * hv)),
                            static_cast<BYTE>(std::min(255.0f, 34.0f + 18.0f * hv)),
                            static_cast<BYTE>(std::min(255.0f, 42.0f + 16.0f * hv)));
    Color bdC = Color(255,
                      static_cast<BYTE>(std::min(255.0f, 246.0f + 9.0f * hv)),
                      static_cast<BYTE>(std::min(255.0f, 78.0f + 22.0f * hv)),
                      static_cast<BYTE>(std::min(255.0f, 84.0f + 22.0f * hv)));
    SolidBrush bg(bgC);
    Pen bd(bdC, 1.0f);
    FillRound(g, x, py, w, h, rad, bg);
    StrokeRound(g, x, py, w, h, rad, bd);

    Font f(DisplayFF(), 10.4f * s, DisplayStyle(), UnitPoint);
    REAL tw = TextW(g, label, f);
    REAL iconW = 19.0f * s, iconH = 13.5f * s, gap = 7.5f * s;
    REAL totalW = iconW + gap + tw;
    REAL sx = x + (w - totalW) * 0.5f;
    REAL icY = py + (h - iconH) * 0.5f;
    SolidBrush wb(Color(255, 255, 255, 255));
    FillRound(g, sx, icY, iconW, iconH, 3.6f * s, wb);
    SolidBrush triBr(bgC);
    PlayIcon(g, sx + iconW * 0.52f, icY + iconH * 0.50f, 5.0f * s, triBr);
    Text(g, label, f, sx + iconW + gap, py + (h - f.GetHeight(&g)) * 0.5f - 0.5f, wb);
    g_hitZones.push_back({id, RectF(x, y, w, h)});
}

static void DangerBtn(Graphics& g, int id, REAL x, REAL y, REAL w, REAL h, const std::wstring& label, REAL s) {
    float hv = g_animUi.GetHover(id);
    bool prs = g_pressedId == id;
    REAL py = prs ? (y + 1.0f * s) : y;
    REAL rad = 9.0f * s;
    Color bgC = prs ? Color(255, 178, 46, 58)
                    : Color(255, static_cast<BYTE>(205 + 18 * hv), static_cast<BYTE>(60 + 12 * hv), static_cast<BYTE>(72 + 12 * hv));
    SolidBrush b(bgC);
    FillRound(g, x, py, w, h, rad, b);
    Pen topHi(Color(56, 255, 255, 255), 1.0f);
    if (w > rad * 2.0f) g.DrawLine(&topHi, x + rad, py + 1.0f, x + w - rad, py + 1.0f);
    Font f(DisplayFF(), 10.8f * s, DisplayStyle(), UnitPoint);
    SolidBrush tb(Color(255, 255, 255, 255));
    REAL tw = TextW(g, label, f);
    Text(g, label, f, x + (w - tw) * 0.5f, py + (h - f.GetHeight(&g)) * 0.5f - 0.5f, tb);
    g_hitZones.push_back({id, RectF(x, y, w, h)});
}

// Elevated matte modal panel (no neon top bar, no white gloss)
static void Panel(Graphics& g, REAL x, REAL y, REAL w, REAL h, REAL s, float alpha = 1.0f) {
    float a = std::max(0.0f, std::min(1.0f, alpha));
    SolidBrush sh(Color(static_cast<BYTE>(110.0f * a), 0, 0, 0));
    FillRound(g, x, y + 6.0f * s, w, h + 4.0f * s, 12.0f * s, sh);
    SolidBrush bg(Color(static_cast<BYTE>(246.0f * a), 21, 24, 32));
    FillRound(g, x, y, w, h, 10.0f * s, bg);
    Pen bd(Color(static_cast<BYTE>(255.0f * a), 52, 58, 74), 1.0f);
    StrokeRound(g, x, y, w, h, 10.0f * s, bd);
}

static void Eyebrow(Graphics& g, const std::wstring& t, REAL x, REAL y, REAL s, bool /*bar*/ = true) {
    Font f(DisplayFF(), std::max(8.8f, 9.2f * s), DisplayStyle(), UnitPoint);
    SolidBrush tb(Color(255, 148, 158, 178));
    Text(g, t, f, x, y, tb);
}

static void Toast(Graphics& g, REAL sw, REAL s) {
    if (g_toastMsg.empty() || GetTickCount64() >= g_toastExpireTick) return;
    Font f(BodyFF(), std::max(9.8f, 10.2f * s), BodyStyle(), UnitPoint);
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
    Font kfont(DisplayFF(), 12.5f * s, DisplayStyle(), UnitPoint);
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
    } else if (iconKind == 9) { // Microphone (Turkce Dublaj)
        StrokeRound(g, cx - ir * 0.34f, cy - ir * 0.88f, ir * 0.68f, ir * 1.06f, ir * 0.34f, ip);
        g.DrawArc(&ip, cx - ir * 0.62f, cy - ir * 0.28f, ir * 1.24f, ir * 0.92f, 0.0f, 180.0f);
        g.DrawLine(&ip, cx, cy + ir * 0.64f, cx, cy + ir * 0.92f);
        g.DrawLine(&ip, cx - ir * 0.38f, cy + ir * 0.92f, cx + ir * 0.38f, cy + ir * 0.92f);
    } else if (iconKind == 10) { // Subtitles / CC Bubble (Turkce Altyazi & Metin)
        StrokeRound(g, cx - ir * 0.88f, cy - ir * 0.62f, ir * 1.76f, ir * 1.24f, ir * 0.24f, ip);
        g.DrawLine(&ip, cx - ir * 0.48f, cy - ir * 0.10f, cx + ir * 0.48f, cy - ir * 0.10f);
        g.DrawLine(&ip, cx - ir * 0.48f, cy + ir * 0.28f, cx + ir * 0.16f, cy + ir * 0.28f);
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
