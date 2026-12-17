// Arka plan onbellegi: gomulu sahne gorseli, sinema karartmasi ve ust cubuk

static void FillGradRect(Graphics& g, REAL x, REAL y, REAL w, REAL h, bool vertical, const Color* cols, const REAL* pos, int n) {
    PointF a = vertical ? PointF(0, y - 2.0f) : PointF(x - 2.0f, 0), b = vertical ? PointF(0, y + h + 2.0f) : PointF(x + w + 2.0f, 0);
    LinearGradientBrush br(a, b, cols[0], cols[n - 1]);
    br.SetInterpolationColors(cols, pos, n);
    g.FillRectangle(&br, x, y, w, h);
}

static void BuildBgCaches(HWND hwnd) {
    HDC screenDc = GetDC(hwnd);

    g_backDc = CreateCompatibleDC(screenDc);
    g_backBmp = CreateCompatibleBitmap(screenDc, g_scrW, g_scrH);
    SelectObject(g_backDc, g_backBmp);

    auto buildOne = [&](HDC& outDc, HBITMAP& outBmp, bool menu) {
        outDc = CreateCompatibleDC(screenDc);
        outBmp = CreateCompatibleBitmap(screenDc, g_scrW, g_scrH);
        SelectObject(outDc, outBmp);

        Graphics g(outDc);
        g.SetSmoothingMode(SmoothingModeAntiAlias);
        g.SetTextRenderingHint(TextRenderingHintClearTypeGridFit);
        g.SetInterpolationMode(InterpolationModeHighQualityBicubic);
        REAL sw = static_cast<REAL>(g_scrW), sh = static_cast<REAL>(g_scrH), s = g_scale;

        Image* bgImg = (g_heroImg && g_heroImg->GetLastStatus() == Ok) ? g_heroImg : g_splashImg;
        if (bgImg && bgImg->GetLastStatus() == Ok) {
            REAL iw = static_cast<REAL>(bgImg->GetWidth()), ih = static_cast<REAL>(bgImg->GetHeight());
            REAL sc = std::max(sw / iw, sh / ih), dw = iw * sc, dh = ih * sc;
            g.DrawImage(bgImg, (sw - dw) * 0.5f, (sh - dh) * 0.5f, dw, dh);
        } else {
            const Color c[4] = {Color(255, 22, 10, 48), Color(255, 92, 22, 86), Color(255, 206, 70, 106), Color(255, 14, 8, 26)};
            const REAL p[4] = {0.0f, 0.45f, 0.66f, 1.0f};
            FillGradRect(g, 0, 0, sw, sh, true, c, p, 4);
        }

        if (menu) {
            const Color lc[4] = {ui::A(ui::kInk, 218), ui::A(ui::kInk, 165), ui::A(ui::kInk, 64), ui::A(ui::kInk, 0)};
            const REAL lp[4] = {0.0f, 0.38f, 0.72f, 1.0f};
            FillGradRect(g, 0, 0, sw * 0.68f, sh, false, lc, lp, 4);
        }
        const Color bc[4] = {ui::A(ui::kInk, 0), ui::A(ui::kInk, 128), ui::A(ui::kInk, 224), ui::A(ui::kInk, 246)};
        const REAL bp[4] = {0.0f, 0.42f, 0.78f, 1.0f};
        REAL by = sh * (menu ? 0.50f : 0.56f);
        FillGradRect(g, 0, by, sw, sh - by, true, bc, bp, 4);

        const Color ec[2] = {Color(0, 0, 0, 0), Color(96, 0, 0, 0)};
        const REAL ep[2] = {0.0f, 1.0f};
        FillGradRect(g, sw - 180.0f * s, 0, 180.0f * s, sh, false, ec, ep, 2);
        ui::Grain(g, sw, sh);

        if (menu) {
            if (g_introImg && g_introImg->GetLastStatus() == Ok) {
                REAL eiw = static_cast<REAL>(g_introImg->GetWidth());
                REAL eih = static_cast<REAL>(g_introImg->GetHeight());
                REAL ew = std::min(248.0f * s, sw * 0.21f);
                REAL eh = ew * (eih / std::max(1.0f, eiw));
                REAL ex = sw * 0.72f - ew * 0.5f;
                REAL ey = 104.0f * s;
                ColorMatrix ecm = {
                    1.0f, 0.0f, 0.0f, 0.0f, 0.0f,
                    0.0f, 1.0f, 0.0f, 0.0f, 0.0f,
                    0.0f, 0.0f, 1.0f, 0.0f, 0.0f,
                    0.0f, 0.0f, 0.0f, 0.93f, 0.0f,
                    0.0f, 0.0f, 0.0f, 0.0f, 1.0f
                };
                ImageAttributes eia;
                eia.SetColorMatrix(&ecm, ColorMatrixFlagsDefault, ColorAdjustTypeBitmap);
                g.DrawImage(g_introImg, RectF(ex, ey, ew, eh), 0.0f, 0.0f, eiw, eih, UnitPixel, &eia);
            }
            REAL barH = 64.0f * s;
            SolidBrush topBg(Color(175, 10, 8, 22));
            g.FillRectangle(&topBg, 0.0f, 0.0f, sw, barH);
            std::unique_ptr<LinearGradientBrush> accent(ui::Vice(0.0f, sw));
            g.FillRectangle(accent.get(), 0.0f, 0.0f, sw, 2.5f * s);
            SolidBrush lineBr(Color(38, 255, 255, 255));
            g.FillRectangle(&lineBr, 0.0f, barH, sw, 1.0f);

            ui::Brand(g, s);
        }
    };

    buildOne(g_bgMenuDc, g_bgMenuBmp, true);
    buildOne(g_bgLoadDc, g_bgLoadBmp, false);
    ReleaseDC(hwnd, screenDc);
}
