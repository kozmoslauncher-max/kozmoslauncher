// Arka plan onbellegi: mat koyu karbon tuval ve sade ust cubuk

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

        if (menu) {
            const Color bgC[3] = {Color(255, 17, 19, 25), Color(255, 12, 13, 17), Color(255, 11, 12, 15)};
            const REAL bgP[3] = {0.0f, 0.36f, 1.0f};
            FillGradRect(g, 0.0f, 0.0f, sw, sh, true, bgC, bgP, 3);
            ui::Grain(g, sw, sh);

            // Subtle Kozmos ambient accent atmosphere (top-right + bottom-left)
            const ui::AccentTheme& th = ui::Theme();
            auto glowBlob = [&](REAL cx, REAL cy, REAL rx, REAL ry, int a) {
                GraphicsPath gp;
                gp.AddEllipse(cx - rx, cy - ry, rx * 2.0f, ry * 2.0f);
                PathGradientBrush pgb(&gp);
                pgb.SetCenterColor(ui::A(th.soft, a));
                Color edgeCol = ui::A(th.soft, 0);
                int cnt = 1;
                pgb.SetSurroundColors(&edgeCol, &cnt);
                g.FillPath(&pgb, &gp);
            };
            glowBlob(sw * 0.90f, sh * 0.14f, sw * 0.34f, sh * 0.38f, 19);
            glowBlob(sw * 0.24f, sh * 0.92f, sw * 0.30f, sh * 0.30f, 13);

            // Quiet K-star brand watermark tucked bottom-right
            ui::DrawKozmosMark(g, g_introImg, sw - 220.0f * s, sh - 210.0f * s, 240.0f * s, 0.032f);

            REAL barH = 38.0f * s;
            SolidBrush topBg(Color(255, 11, 12, 15));
            g.FillRectangle(&topBg, 0.0f, 0.0f, sw, barH);
            SolidBrush lineBr(Color(22, 255, 255, 255));
            g.FillRectangle(&lineBr, 0.0f, barH, sw, 1.0f);
        } else {
            SolidBrush loadBg(Color(255, 9, 10, 13));
            g.FillRectangle(&loadBg, 0.0f, 0.0f, sw, sh);
        }
    };

    buildOne(g_bgMenuDc, g_bgMenuBmp, true);
    buildOne(g_bgLoadDc, g_bgLoadBmp, false);
    ReleaseDC(hwnd, screenDc);
}
