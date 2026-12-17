// Ortak GDI+ cizim bilesenleri

static void WinCtrlIcon(Graphics& g, REAL cx, REAL cy, REAL r, const Pen& p, int kind) {
    if (kind == 0) {
        g.DrawLine(&p, cx - r, cy + 1.0f, cx + r, cy + 1.0f);
    } else if (kind == 1) {
        g.DrawRectangle(&p, cx - r * 0.82f, cy - r * 0.82f, r * 1.64f, r * 1.64f);
    } else if (kind == 2) {
        REAL off = r * 0.25f;
        g.DrawRectangle(&p, cx - r * 0.78f + off, cy - r * 0.78f - off, r * 1.32f, r * 1.32f);
        SolidBrush fill(Color(240, 14, 10, 24));
        g.FillRectangle(&fill, cx - r * 0.78f - off, cy - r * 0.78f + off, r * 1.32f, r * 1.32f);
        g.DrawRectangle(&p, cx - r * 0.78f - off, cy - r * 0.78f + off, r * 1.32f, r * 1.32f);
    } else {
        g.DrawLine(&p, cx - r * 0.78f, cy - r * 0.78f, cx + r * 0.78f, cy + r * 0.78f);
        g.DrawLine(&p, cx + r * 0.78f, cy - r * 0.78f, cx - r * 0.78f, cy + r * 0.78f);
    }
}

namespace ui {

static const Color kPink(255, 255, 42, 146), kCoral(255, 255, 104, 88), kOrange(255, 255, 162, 84), kCyan(255, 0, 245, 212);
static const Color kInk(255, 12, 9, 22);
static inline Color A(const Color& c, int a) { return Color(static_cast<BYTE>(std::max(0, std::min(255, a))), c.GetR(), c.GetG(), c.GetB()); }

static StringFormat* Typo() {
    static StringFormat* f = nullptr;
    if (!f) {
        f = StringFormat::GenericTypographic()->Clone();
        f->SetFormatFlags(f->GetFormatFlags() | StringFormatFlagsMeasureTrailingSpaces | StringFormatFlagsNoWrap);
    }
    return f;
}
static const wchar_t* HeavyFamily() { return kzl::g_lang == kzl::L_ZH ? L"Microsoft YaHei UI" : L"Segoe UI Black"; }
static const wchar_t* SemiFamily() { return kzl::g_lang == kzl::L_ZH ? L"Microsoft YaHei UI" : L"Segoe UI Semibold"; }

static REAL TextW(Graphics& g, const std::wstring& t, const Font& f) {
    if (t.empty()) return 0;
    RectF r;
    g.MeasureString(t.c_str(), static_cast<INT>(t.size()), &f, PointF(0, 0), Typo(), &r);
    return r.Width;
}
static REAL TrackW(Graphics& g, const std::wstring& t, const Font& f, REAL tr) {
    REAL w = 0;
    for (size_t i = 0; i < t.size(); ++i) w += TextW(g, t.substr(i, 1), f);
    return w + tr * (t.empty() ? 0 : static_cast<REAL>(t.size() - 1));
}
static void Track(Graphics& g, const std::wstring& t, const Font& f, REAL x, REAL y, const Brush& b, REAL tr) {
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
    while (!t.empty() && TextW(g, t + L"\x2026", f) > maxW) t.pop_back();
    return t + L"\x2026";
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
    LinearGradientBrush* br = new LinearGradientBrush(PointF(x0, 0), PointF(x1 + 1.0f, 0), A(kPink, alpha), A(kOrange, alpha));
    Color cols[3] = {A(kPink, alpha), A(kCoral, alpha), A(kOrange, alpha)};
    REAL pos[3] = {0.0f, 0.52f, 1.0f};
    br->SetInterpolationColors(cols, pos, 3);
    return br;
}

static REAL Keycap(Graphics& g, const std::wstring& t, REAL x, REAL yMid, REAL s) {
    FontFamily ff(kzl::UiFont());
    Font f(&ff, std::max(8.8f, 9.0f * s), FontStyleBold, UnitPoint);
    REAL w = TextW(g, t, f) + 16.0f * s, h = 23.0f * s;
    SolidBrush bg(Color(42, 255, 255, 255));
    Pen bd(Color(92, 255, 255, 255), 1.0f * s);
    FillRound(g, x, yMid - h / 2, w, h, 5.0f * s, bg);
    StrokeRound(g, x, yMid - h / 2, w, h, 5.0f * s, bd);
    SolidBrush tb(Color(246, 255, 255, 255));
    StringFormat sc;
    sc.SetAlignment(StringAlignmentCenter);
    sc.SetLineAlignment(StringAlignmentCenter);
    g.DrawString(t.c_str(), -1, &f, RectF(x, yMid - h / 2, w, h), &sc, &tb);
    return w;
}

static void PlayIcon(Graphics& g, REAL cx, REAL cy, REAL sz, const Brush& b) {
    PointF p[3] = {PointF(cx - sz * 0.45f, cy - sz * 0.55f), PointF(cx - sz * 0.45f, cy + sz * 0.55f), PointF(cx + sz * 0.6f, cy)};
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
    bool prs = (g_pressedId == id);
    REAL oy = prs ? 1.0f * s : -0.8f * hv * s;
    Color baseCol = closeDanger
        ? Color(static_cast<BYTE>(20 + 215 * hv), static_cast<BYTE>(24 + 181 * hv), static_cast<BYTE>(24 + 18 * hv), static_cast<BYTE>(34 + 38 * hv))
        : Color(static_cast<BYTE>(20 + 34 * hv), 255, 255, 255);
    SolidBrush bg(baseCol);
    FillRound(g, x, y + oy, w, h, 8.0f * s, bg);
    Pen bd(closeDanger ? Color(static_cast<BYTE>(24 + 190 * hv), 255, 130, 145)
                       : Color(static_cast<BYTE>(26 + 96 * hv), 255, 255, 255), 1.0f * s);
    StrokeRound(g, x, y + oy, w, h, 8.0f * s, bd);
    Pen ip(hov ? Color(255, 255, 255, 255) : Color(210, 240, 240, 250), 1.6f * s);
    ip.SetLineCap(LineCapRound, LineCapRound, DashCapFlat);
    WinCtrlIcon(g, x + w * 0.5f, y + h * 0.5f + oy, 5.2f * s, ip, kind);
    g_hitZones.push_back({id, RectF(x, y, w, h)});
}

// PS5 tarzi yumusak cam efektli + Vice gun batimi ana dugme
static void PrimaryBtn(Graphics& g, int id, REAL x, REAL y, REAL w, REAL h, const std::wstring& label, REAL s, bool play = false, bool enabled = true) {
    float hv = enabled ? g_animUi.GetHover(id) : 0.0f;
    bool prs = enabled && g_pressedId == id;
    REAL dy = prs ? 1.5f * s : (-2.5f * hv * s);
    REAL yy = y + dy;
    REAL rad = 11.0f * s;
    if (enabled) {
        const REAL gl[3] = {16.0f + 4.0f * hv, 9.5f + 2.5f * hv, 4.0f + 1.0f * hv};
        const int ga[3] = {static_cast<int>(14 + 16 * hv), static_cast<int>(22 + 22 * hv), static_cast<int>(34 + 28 * hv)};
        for (int i = 0; i < 3; ++i) {
            std::unique_ptr<LinearGradientBrush> b(Vice(x, x + w, ga[i]));
            FillRound(g, x - gl[i] * s, yy - gl[i] * s + 3.5f * s, w + 2 * gl[i] * s, h + 2 * gl[i] * s, rad + gl[i] * s, *b);
        }
        auto mix = [&](const Color& a, const Color& b) {
            return Color(255,
                static_cast<BYTE>(a.GetR() + (b.GetR() - a.GetR()) * hv),
                static_cast<BYTE>(a.GetG() + (b.GetG() - a.GetG()) * hv),
                static_cast<BYTE>(a.GetB() + (b.GetB() - a.GetB()) * hv));
        };
        Color c0 = mix(kPink, Color(255, 255, 86, 178));
        Color c1 = mix(kCoral, Color(255, 255, 138, 114));
        Color c2 = mix(kOrange, Color(255, 255, 192, 116));
        LinearGradientBrush fill(PointF(x, yy), PointF(x + w + 1.0f, yy + h), c0, c2);
        Color cols[3] = {c0, c1, c2};
        REAL pos[3] = {0.0f, 0.52f, 1.0f};
        fill.SetInterpolationColors(cols, pos, 3);
        FillRound(g, x, yy, w, h, rad, fill);

        GraphicsPath clip;
        RoundPath(clip, x, yy, w, h, rad);
        g.SetClip(&clip);
        LinearGradientBrush sheen(PointF(0, yy - 1.0f), PointF(0, yy + h * 0.52f),
                                    Color(static_cast<BYTE>(64 + 28 * hv), 255, 255, 255), Color(0, 255, 255, 255));
        g.FillRectangle(&sheen, x, yy, w, h * 0.52f);
        if (hv > 0.04f) {
            REAL sx = x - w * 0.25f + hv * (w * 1.2f);
            PointF gpPts[4] = {
                PointF(sx, yy), PointF(sx + 38.0f * s, yy),
                PointF(sx + 12.0f * s, yy + h), PointF(sx - 26.0f * s, yy + h)
            };
            SolidBrush glb(Color(static_cast<BYTE>(46 * sinf(hv * 3.14159f)), 255, 255, 255));
            g.FillPolygon(&glb, gpPts, 4);
        }
        LinearGradientBrush bot(PointF(0, yy + h * 0.72f), PointF(0, yy + h + 1.0f), Color(0, 0, 0, 0), Color(48, 14, 6, 28));
        g.FillRectangle(&bot, x, yy + h * 0.72f, w, h * 0.30f);
        g.ResetClip();

        Pen rim(Color(static_cast<BYTE>(75 + 115 * hv), 255, 255, 255), (1.0f + 0.6f * hv) * s);
        StrokeRound(g, x + 0.6f * s, yy + 0.6f * s, w - 1.2f * s, h - 1.2f * s, rad, rim);
    } else {
        SolidBrush b(Color(44, 255, 255, 255));
        FillRound(g, x, yy, w, h, rad, b);
        Pen rim(Color(30, 255, 255, 255), 1.0f * s);
        StrokeRound(g, x, yy, w, h, rad, rim);
    }
    FontFamily ff(HeavyFamily());
    Font f(&ff, 12.2f * s, FontStyleRegular, UnitPoint);
    SolidBrush tb(enabled ? Color(255, 255, 255, 255) : Color(138, 255, 255, 255));
    REAL tr = 2.0f * s, tw = TrackW(g, label, f, tr), icon = play ? 24.0f * s : 0.0f;
    REAL tx = x + (w - tw - icon) / 2 + icon, th = f.GetHeight(&g);
    if (play) PlayIcon(g, tx - 16.0f * s, yy + h / 2, 10.5f * s, tb);
    Track(g, label, f, tx, yy + (h - th) / 2, tb, tr);
    if (enabled) g_hitZones.push_back({id, RectF(x, y, w, h)});
}

// Cercevesiz PS5 buzlu cam ikincil dugme
static void GhostBtn(Graphics& g, int id, REAL x, REAL y, REAL w, REAL h, const std::wstring& label, REAL s, bool danger = false, bool dot = false) {
    float hv = g_animUi.GetHover(id);
    bool prs = g_pressedId == id;
    REAL yy = y + (prs ? 1.5f * s : (-2.0f * hv * s));
    REAL rad = 11.0f * s;
    SolidBrush sh(Color(static_cast<BYTE>(68 + 38 * hv), 0, 0, 0));
    FillRound(g, x + 2.0f * s, yy + (4.0f + 2.0f * hv) * s, w, h, rad, sh);
    Color bgC = danger
        ? Color(static_cast<BYTE>(180 + 40 * hv), static_cast<BYTE>(26 + 38 * hv), static_cast<BYTE>(14 + 10 * hv), static_cast<BYTE>(30 + 12 * hv))
        : Color(static_cast<BYTE>(175 + 45 * hv), static_cast<BYTE>(20 + 20 * hv), static_cast<BYTE>(16 + 18 * hv), static_cast<BYTE>(36 + 30 * hv));
    SolidBrush bg(bgC);
    FillRound(g, x, yy, w, h, rad, bg);
    GraphicsPath clip;
    RoundPath(clip, x, yy, w, h, rad);
    g.SetClip(&clip);
    LinearGradientBrush sheen(PointF(0, yy), PointF(0, yy + h * 0.54f),
                                Color(static_cast<BYTE>(16 + 24 * hv), 255, 255, 255), Color(0, 255, 255, 255));
    g.FillRectangle(&sheen, x, yy, w, h * 0.54f);
    g.ResetClip();
    Color rimCol = danger
        ? Color(static_cast<BYTE>(36 + 165 * hv), 255, 118, 138)
        : Color(static_cast<BYTE>(28 + 115 * hv), 255, 255, 255);
    Pen bd(rimCol, (0.9f + 0.6f * hv) * s);
    StrokeRound(g, x, yy, w, h, rad, bd);
    FontFamily ff(HeavyFamily());
    Font f(&ff, 10.6f * s, FontStyleRegular, UnitPoint);
    SolidBrush tb(danger ? Color(245, 255, 168, 180) : Color(248, 255, 255, 255));
    REAL tr = 1.5f * s, tw = TrackW(g, label, f, tr);
    Track(g, label, f, x + (w - tw) / 2, yy + (h - f.GetHeight(&g)) / 2, tb, tr);
    if (dot) {
        SolidBrush d(kPink);
        g.FillEllipse(&d, x + w - 16.0f * s, yy + 7.0f * s, 9.0f * s, 9.0f * s);
    }
    g_hitZones.push_back({id, RectF(x, y, w, h)});
}

static void DiscordBtn(Graphics& g, int id, REAL x, REAL y, REAL w, REAL h, const std::wstring& label, REAL s) {
    float hv = g_animUi.GetHover(id);
    bool prs = g_pressedId == id;
    REAL yy = y + (prs ? 1.5f * s : (-2.0f * hv * s));
    REAL rad = h * 0.5f;
    SolidBrush sh(Color(static_cast<BYTE>(75 + 45 * hv), 20, 24, 64));
    FillRound(g, x, yy + 3.0f * s, w, h, rad, sh);
    LinearGradientBrush bg(PointF(x, yy), PointF(x + w, yy + h),
                           Color(255, static_cast<BYTE>(88 + 20 * hv), static_cast<BYTE>(101 + 22 * hv), 242),
                           Color(255, static_cast<BYTE>(71 + 20 * hv), static_cast<BYTE>(82 + 20 * hv), 214));
    FillRound(g, x, yy, w, h, rad, bg);
    GraphicsPath clip;
    RoundPath(clip, x, yy, w, h, rad);
    g.SetClip(&clip);
    LinearGradientBrush sheen(PointF(0, yy), PointF(0, yy + h * 0.52f),
                                Color(static_cast<BYTE>(34 + 28 * hv), 255, 255, 255), Color(0, 255, 255, 255));
    g.FillRectangle(&sheen, x, yy, w, h * 0.52f);
    g.ResetClip();
    Pen rim(Color(static_cast<BYTE>(55 + 145 * hv), 255, 255, 255), (1.0f + 0.5f * hv) * s);
    StrokeRound(g, x, yy, w, h, rad, rim);

    FontFamily ff(HeavyFamily());
    Font f(&ff, 9.2f * s, FontStyleRegular, UnitPoint);
    REAL tr = 1.4f * s, tw = TrackW(g, label, f, tr);
    REAL iconSz = 14.5f * s, gap = 8.0f * s;
    REAL totalW = iconSz * 1.24f + gap + tw;
    REAL sx = x + (w - totalW) * 0.5f;
    kzfx::DrawDiscordIcon(g, sx + iconSz * 0.62f, yy + h * 0.5f, iconSz,
                          Color(255, 255, 255, 255), Color(255, 88, 101, 242));
    SolidBrush tb(Color(255, 255, 255, 255));
    Track(g, label, f, sx + iconSz * 1.24f + gap, yy + (h - f.GetHeight(&g)) * 0.5f, tb, tr);
    g_hitZones.push_back({id, RectF(x, y, w, h)});
}

static void DangerBtn(Graphics& g, int id, REAL x, REAL y, REAL w, REAL h, const std::wstring& label, REAL s) {
    float hv = g_animUi.GetHover(id);
    bool prs = g_pressedId == id;
    REAL yy = y + (prs ? 1.5f * s : (-2.0f * hv * s));
    REAL rad = 11.0f * s;
    LinearGradientBrush b(PointF(x, yy), PointF(x + w + 1.0f, yy + h),
                          Color(255, static_cast<BYTE>(206 + 36 * hv), static_cast<BYTE>(42 + 24 * hv), static_cast<BYTE>(70 + 24 * hv)),
                          Color(255, static_cast<BYTE>(232 + 23 * hv), static_cast<BYTE>(82 + 36 * hv), static_cast<BYTE>(70 + 22 * hv)));
    FillRound(g, x, yy, w, h, rad, b);
    GraphicsPath clip;
    RoundPath(clip, x, yy, w, h, rad);
    g.SetClip(&clip);
    LinearGradientBrush sheen(PointF(0, yy), PointF(0, yy + h * 0.50f), Color(55, 255, 255, 255), Color(0, 255, 255, 255));
    g.FillRectangle(&sheen, x, yy, w, h * 0.50f);
    g.ResetClip();
    Pen rim(Color(static_cast<BYTE>(65 + 115 * hv), 255, 255, 255), 1.0f * s);
    StrokeRound(g, x, yy, w, h, rad, rim);
    FontFamily ff(HeavyFamily());
    Font f(&ff, 10.6f * s, FontStyleRegular, UnitPoint);
    SolidBrush tb(Color(255, 255, 255, 255));
    REAL tr = 1.5f * s, tw = TrackW(g, label, f, tr);
    Track(g, label, f, x + (w - tw) / 2, yy + (h - f.GetHeight(&g)) / 2, tb, tr);
    g_hitZones.push_back({id, RectF(x, y, w, h)});
}

// Cercevesiz PS5 yumusak cam panel
static void Panel(Graphics& g, REAL x, REAL y, REAL w, REAL h, REAL s) {
    SolidBrush sh1(Color(75, 0, 0, 0));
    FillRound(g, x - 4.0f * s, y + 6.0f * s, w + 8.0f * s, h + 14.0f * s, 20.0f * s, sh1);
    SolidBrush sh2(Color(110, 0, 0, 0));
    FillRound(g, x + 2.0f * s, y + 8.0f * s, w, h, 16.0f * s, sh2);
    SolidBrush bg(Color(238, 13, 10, 24));
    FillRound(g, x, y, w, h, 16.0f * s, bg);
    LinearGradientBrush hi(PointF(x, y), PointF(x, y + h * 0.40f), Color(16, 255, 255, 255), Color(0, 255, 255, 255));
    FillRound(g, x, y, w, h * 0.40f, 16.0f * s, hi);
    Pen bd(Color(24, 255, 255, 255), 1.0f * s);
    StrokeRound(g, x, y, w, h, 16.0f * s, bd);
    GraphicsPath clip;
    RoundPath(clip, x, y, w, h, 16.0f * s);
    g.SetClip(&clip);
    std::unique_ptr<LinearGradientBrush> top(Vice(x, x + w, 135));
    g.FillRectangle(top.get(), x, y, w, 1.5f * s);
    g.ResetClip();
}

static void Eyebrow(Graphics& g, const std::wstring& t, REAL x, REAL y, REAL s, bool bar = true) {
    FontFamily ff(HeavyFamily());
    Font f(&ff, 9.4f * s, FontStyleRegular, UnitPoint);
    REAL tx = x;
    if (bar) {
        std::unique_ptr<LinearGradientBrush> b(Vice(x, x + 32.0f * s));
        g.FillRectangle(b.get(), x, y + f.GetHeight(&g) / 2 - 1.5f * s, 32.0f * s, 3.0f * s);
        tx += 42.0f * s;
    }
    REAL w = TrackW(g, t, f, 3.6f * s);
    std::unique_ptr<LinearGradientBrush> tb(Vice(tx, tx + w));
    Track(g, t, f, tx, y, *tb, 3.6f * s);
}

static void Toast(Graphics& g, REAL sw, REAL s) {
    if (g_toastMsg.empty() || GetTickCount64() >= g_toastExpireTick) return;
    FontFamily ff(SemiFamily());
    Font f(&ff, 10.8f * s, FontStyleRegular, UnitPoint);
    REAL w = TextW(g, g_toastMsg, f) + 56.0f * s, h = 44.0f * s, x = (sw - w) / 2, y = 78.0f * s;
    SolidBrush bg(Color(246, 16, 11, 28));
    FillRound(g, x, y, w, h, 8.0f * s, bg);
    Pen bd(A(kCyan, 160), 1.1f * s);
    StrokeRound(g, x, y, w, h, 8.0f * s, bd);
    std::unique_ptr<LinearGradientBrush> bar(Vice(x, x + 4.0f * s));
    g.FillRectangle(bar.get(), x + 12.0f * s, y + 10.0f * s, 4.0f * s, h - 20.0f * s);
    SolidBrush tb(Color(255, 255, 255, 255));
    Text(g, g_toastMsg, f, x + 28.0f * s, y + (h - f.GetHeight(&g)) / 2, tb);
}

static void Brand(Graphics& g, REAL s) {
    REAL x = 28.0f * s, y = 13.0f * s, bh = 38.0f * s;
    if (g_logoImg && g_logoImg->GetLastStatus() == Ok) {
        REAL iw = static_cast<REAL>(g_logoImg->GetWidth()), ih = static_cast<REAL>(g_logoImg->GetHeight());
        REAL w = std::min(bh * iw / std::max(1.0f, ih), 120.0f * s), h = w * ih / std::max(1.0f, iw);
        g.DrawImage(g_logoImg, x, y + (bh - h) / 2, w, h);
        x += w + 16.0f * s;
        SolidBrush div(Color(56, 255, 255, 255));
        g.FillRectangle(&div, x, y + 6.0f * s, 1.0f * s, bh - 12.0f * s);
        x += 16.0f * s;
    }
    FontFamily kf(L"Segoe UI Black");
    Font kfont(&kf, 14.5f * s, FontStyleRegular, UnitPoint);
    REAL kw = TrackW(g, L"KOZMOS LAUNCHER", kfont, 2.4f * s);
    std::unique_ptr<LinearGradientBrush> kb(Vice(x, x + kw));
    Track(g, L"KOZMOS LAUNCHER", kfont, x, y + 2.0f * s, *kb, 2.4f * s);
    FontFamily sf(L"Segoe UI Semibold");
    Font sfont(&sf, 7.6f * s, FontStyleRegular, UnitPoint);
    SolidBrush mb(Color(156, 255, 255, 255));
    Track(g, L"PC EDITION", sfont, x + 2.0f * s, y + 27.0f * s, mb, 2.6f * s);
}

static void Grain(Graphics& g, REAL sw, REAL sh) {
    Bitmap noise(128, 128, PixelFormat32bppARGB);
    unsigned v = 0x2545F491u;
    for (int yy = 0; yy < 128; ++yy)
        for (int xx = 0; xx < 128; ++xx) {
            v ^= v << 13; v ^= v >> 17; v ^= v << 5;
            BYTE c = static_cast<BYTE>(v & 0xFF);
            noise.SetPixel(xx, yy, Color(static_cast<BYTE>(7), c, c, c));
        }
    TextureBrush tb(&noise, WrapModeTile);
    g.FillRectangle(&tb, 0.0f, 0.0f, sw, sh);
}

}  // namespace ui
