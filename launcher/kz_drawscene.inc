static void DrawScene(HWND hwnd, HDC hdcWin) {
    (void)hwnd;
    g_hitZones.clear();

    HDC srcBg = (g_uiState == UI_LOADING) ? g_bgLoadDc : g_bgMenuDc;
    BitBlt(g_backDc, 0, 0, g_scrW, g_scrH, srcBg, 0, 0, SRCCOPY);

    {
        Graphics g(g_backDc);
        g.SetSmoothingMode(SmoothingModeAntiAlias);
        g.SetTextRenderingHint(TextRenderingHintAntiAliasGridFit);
        g.SetInterpolationMode(InterpolationModeHighQualityBicubic);

        REAL sw = static_cast<REAL>(g_scrW), sh = static_cast<REAL>(g_scrH), s = g_scale;
        const FontFamily* df = ui::DisplayFF();
        const FontFamily* bf = ui::BodyFF();
        const INT ds = ui::DisplayStyle();
        const INT bs = ui::BodyStyle();
        SolidBrush textBr(ui::kText);
        SolidBrush subBr(ui::kSub);
        SolidBrush dimBr(ui::kDim);
        SolidBrush goldBr(ui::kGold);
        SolidBrush greenBr(ui::kGreen);
        SolidBrush redBr(ui::kRed);
        StringFormat sfCenter; sfCenter.SetAlignment(StringAlignmentCenter); sfCenter.SetLineAlignment(StringAlignmentCenter);
        StringFormat sfLeftMid; sfLeftMid.SetLineAlignment(StringAlignmentCenter); sfLeftMid.SetFormatFlags(StringFormatFlagsNoWrap); sfLeftMid.SetTrimming(StringTrimmingEllipsisCharacter);
        StringFormat sfRightMid; sfRightMid.SetAlignment(StringAlignmentFar); sfRightMid.SetLineAlignment(StringAlignmentCenter); sfRightMid.SetFormatFlags(StringFormatFlagsNoWrap);

        if (g_uiState == UI_LOADING) {
            // Pitch-black Rockstar-style shimmering hollow K-star launch screen
            SolidBrush pitchBg(Color(255, 5, 6, 8));
            g.FillRectangle(&pitchBg, 0.0f, 0.0f, sw, sh);

            REAL cx = sw * 0.5f, cy = sh * 0.40f;
            kzfx::DrawShimmerHollowKStar(g, cx, cy, 108.0f * s, s, g_animPhase, 1.0f);

            REAL ty = cy + 80.0f * s;
            if (g_selectedIdx >= 0 && g_selectedIdx < static_cast<int>(g_profiles.size())) {
                Font pF(df, 18.0f * s, ds, UnitPoint);
                std::wstring nm = ui::Ellipsize(g, g_profiles[g_selectedIdx].name, pF, sw * 0.55f);
                g.DrawString(nm.c_str(), -1, &pF, RectF(0.0f, ty, sw, 30.0f * s), &sfCenter, &textBr);
                ty += 34.0f * s;
            }

            SolidBrush loadTxtBr(Color(255, 218, 224, 236));
            Font lf(bf, std::max(10.5f, 11.2f * s), bs, UnitPoint);
            std::wstring loadLine = T(g_loadText.c_str());
            if (!g_loadSuffix.empty()) loadLine += g_loadSuffix;
            g.DrawString(loadLine.c_str(), -1, &lf, RectF(0.0f, ty, sw, 26.0f * s), &sfCenter, &loadTxtBr);
            ty += 36.0f * s;

            REAL barW = 340.0f * s, barH = std::max(8.0f, 10.0f * s);
            REAL barX = cx - barW * 0.5f;
            SolidBrush trk(Color(255, 27, 31, 41));
            SolidBrush amberBr(Color(255, 236, 152, 42));
            ui::FillRound(g, barX, ty, barW, barH, barH * 0.5f, trk);
            REAL segW = barW * 0.36f;
            float phase = fmodf(g_animPhase * 0.85f, 1.0f);
            REAL segX = barX - segW + (barW + segW) * phase;
            GraphicsState st = g.Save();
            g.SetClip(RectF(barX, ty - 1.0f, barW, barH + 2.0f));
            ui::FillRound(g, segX, ty, segW, barH, barH * 0.5f, amberBr);
            g.Restore(st);
        } else {
            // ================= MODERN 60PX TOP-BAR KOZMOS SHELL =================
            const REAL topBarH = 60.0f * s;
            const REAL footBarH = 44.0f * s;

            bool isAnasayfa = (g_uiState == UI_SELECT && g_navPage == NAV_ANASAYFA);
            bool isHome = (g_uiState == UI_SELECT && g_navPage == NAV_HOME);
            bool isOnline = (g_uiState == UI_SELECT && g_navPage == NAV_ONLINE);
            bool isTopluluk = (g_uiState == UI_SELECT && g_navPage == NAV_TOPLULUK);
            bool isSaves = (g_uiState == UI_SELECT && g_navPage == NAV_SAVES);
            bool isMods = (g_uiState == UI_SELECT && g_navPage == NAV_MODS);
            bool isSet = (g_uiState == UI_SETTINGS && kz::S.tab != kz::T_DESTEK);
            bool isSup = (g_uiState == UI_SETTINGS && kz::S.tab == kz::T_DESTEK);
            bool hasUpdBadge = kz::S.updAvailable || (kz::S.ghRel.ok && kz::S.ghRel.updateAvailable) || kz::S.pkgRestart;

            // Keep update popover positions known for overlay draw
            REAL updBtnX = 0.0f, updBtnW = 34.0f * s, ctrlH = 30.0f * s, ctrlY = (topBarH - ctrlH) * 0.5f;
            REAL playBtnX = 0.0f, playBtnY = 0.0f, playBtnTotalW = 242.0f * s;

            // Top bar surface
            {
                LinearGradientBrush tbBg(PointF(0.0f, 0.0f), PointF(0.0f, topBarH),
                                         Color(255, 20, 23, 32), Color(255, 14, 17, 24));
                g.FillRectangle(&tbBg, 0.0f, 0.0f, sw, topBarH);
                SolidBrush tbLine(Color(255, 36, 42, 56));
                g.FillRectangle(&tbLine, 0.0f, topBarH - 1.0f, sw, 1.0f);

                // Left: Brand mark + crisp Kozmos + readable version
                REAL lx = 22.0f * s;
                ui::DrawKozmosMark(g, g_introImg, lx, (topBarH - 31.0f * s) * 0.5f, 31.0f * s);
                lx += 42.0f * s;
                Font brF(df, 16.0f * s, ds, UnitPoint);
                Font verF(bf, std::max(9.2f, 9.8f * s), bs, UnitPoint);
                ui::Text(g, L"Kozmos", brF, lx, topBarH * 0.5f - 21.0f * s, textBr);
                std::wstring curV = L"v" + kzpk::InstalledVersion(g_baseDir, KOZMOS_VERSION);
                ui::Text(g, curV, verF, lx, topBarH * 0.5f + 3.0f * s, dimBr);
                if (hasUpdBadge) {
                    g.FillEllipse(&goldBr, lx + ui::TextW(g, L"Kozmos", brF) + 7.0f * s, topBarH * 0.5f - 12.0f * s, 6.5f * s, 6.5f * s);
                }
                g_hitZones.push_back({HIT_BTN_UPDATE, RectF(16.0f * s, 6.0f * s, 140.0f * s, topBarH - 12.0f * s)});

                // Center: Separate standalone top-bar tabs with illuminated glowing letters (NO outer box!)
                Font navF(df, std::max(10.4f, 10.9f * s), ds, UnitPoint);
                const ui::AccentTheme& th = ui::Theme();
                struct TopNav { int id; const wchar_t* lbl; bool active; bool badge; };
                const TopNav tnav[8] = {
                    {HIT_NAV_ANASAYFA, L"ANASAYFA", isAnasayfa, false},
                    {HIT_NAV_HOME, L"OYNA", isHome, false},
                    {HIT_NAV_ONLINE, L"ONLINE", isOnline, kzon::S.serverRunning},
                    {HIT_NAV_COMMUNITY, L"TOPLULUK", isTopluluk, false},
                    {HIT_NAV_SAVES, L"KAYITLAR", isSaves, false},
                    {HIT_NAV_MODS, L"MODLAR", isMods, false},
                    {HIT_BTN_SETTINGS, L"AYARLAR", isSet, hasUpdBadge},
                    {HIT_BTN_SUPPORT, L"DESTEK", isSup, false},
                };
                const REAL navGap = 10.0f * s;
                REAL nwArr[8] = {};
                REAL totalNW = 0.0f;
                for (int i = 0; i < 8; ++i) {
                    nwArr[i] = ui::TextW(g, T(tnav[i].lbl), navF) + 14.0f * s;
                    totalNW += nwArr[i] + (i > 0 ? navGap : 0.0f);
                }
                REAL nxStart = (sw - totalNW) * 0.5f;

                REAL nx = nxStart;
                for (int i = 0; i < 8; ++i) {
                    float hv = g_animUi.GetHover(tnav[i].id);
                    if (tnav[i].active) {
                        // Stationary upward glow aura + crisp glowing underline directly on the active tab
                        LinearGradientBrush aura(
                            PointF(nx, topBarH - 2.0f * s),
                            PointF(nx, topBarH * 0.25f),
                            ui::A(th.top, 54), ui::A(th.top, 0));
                        g.FillRectangle(&aura, nx - 2.0f * s, topBarH * 0.25f, nwArr[i] + 4.0f * s, topBarH * 0.75f - 2.0f * s);
                        SolidBrush barGlow(ui::A(th.bright, 76));
                        ui::FillRound(g, nx + 4.0f * s, topBarH - 6.5f * s, nwArr[i] - 8.0f * s, 6.0f * s, 3.0f * s, barGlow);
                        SolidBrush actLine(th.bright);
                        ui::FillRound(g, nx + 8.0f * s, topBarH - 4.0f * s, nwArr[i] - 16.0f * s, 3.0f * s, 1.5f * s, actLine);
                        // Luminous soft-glow pass + crisp illuminated white text
                        SolidBrush glowTxt(ui::A(th.bright, 96));
                        g.DrawString(T(tnav[i].lbl), -1, &navF, RectF(nx, 0.8f * s, nwArr[i], topBarH - 4.0f * s), &sfCenter, &glowTxt);
                        SolidBrush glowTxt2(ui::A(th.top, 60));
                        g.DrawString(T(tnav[i].lbl), -1, &navF, RectF(nx, -0.8f * s, nwArr[i], topBarH - 4.0f * s), &sfCenter, &glowTxt2);
                        SolidBrush litTxt(Color(255, 255, 255, 255));
                        g.DrawString(T(tnav[i].lbl), -1, &navF, RectF(nx, 0.0f, nwArr[i], topBarH - 4.0f * s), &sfCenter, &litTxt);
                    } else {
                        if (hv > 0.04f) {
                            LinearGradientBrush hAura(
                                PointF(nx, topBarH - 2.0f * s),
                                PointF(nx, 14.0f * s),
                                ui::A(th.bright, static_cast<int>(28 * hv)), ui::A(th.bright, 0));
                            g.FillRectangle(&hAura, nx, 14.0f * s, nwArr[i], topBarH - 16.0f * s);
                            SolidBrush hLine(ui::A(th.bright, static_cast<int>(130 * hv)));
                            ui::FillRound(g, nx + 8.0f * s, topBarH - 3.5f * s, nwArr[i] - 16.0f * s, 2.0f * s, 1.0f * s, hLine);
                        }
                        SolidBrush nBr(Color(255,
                            static_cast<BYTE>(154 + 90 * hv),
                            static_cast<BYTE>(164 + 84 * hv),
                            static_cast<BYTE>(182 + 70 * hv)));
                        g.DrawString(T(tnav[i].lbl), -1, &navF, RectF(nx, 0.0f, nwArr[i], topBarH - 4.0f * s), &sfCenter, &nBr);
                    }
                    if (tnav[i].badge) {
                        g.FillEllipse(&goldBr, nx + nwArr[i] - 7.0f * s, 12.0f * s, 6.0f * s, 6.0f * s);
                    }
                    g_hitZones.push_back({tnav[i].id, RectF(nx, 6.0f * s, nwArr[i], topBarH - 10.0f * s)});
                    nx += nwArr[i] + navGap;
                }

                // Right: Download/Update Icon + Language Pill + Crisp Window Controls
                REAL cw = 34.0f * s;
                REAL rightEdge = sw - 16.0f * s;
                ui::WinCtrlBtn(g, HIT_WIN_CLOSE, rightEdge - cw, ctrlY, cw, ctrlH, 3, s, true);
                ui::WinCtrlBtn(g, HIT_WIN_MIN, rightEdge - cw * 2.0f - 6.0f * s, ctrlY, cw, ctrlH, 0, s, false);

                REAL lw = 44.0f * s, lxBtn = rightEdge - cw * 2.0f - 18.0f * s - lw;
                float lhv = g_animUi.GetHover(HIT_BTN_LANG);
                SolidBrush lBg(Color(255, static_cast<BYTE>(25 + 12 * lhv), static_cast<BYTE>(29 + 12 * lhv), static_cast<BYTE>(38 + 16 * lhv)));
                Pen lBd(Color(255, static_cast<BYTE>(50 + 24 * lhv), static_cast<BYTE>(56 + 24 * lhv), static_cast<BYTE>(72 + 28 * lhv)), 1.0f);
                ui::FillRound(g, lxBtn, ctrlY, lw, ctrlH, 7.0f * s, lBg);
                ui::StrokeRound(g, lxBtn, ctrlY, lw, ctrlH, 7.0f * s, lBd);
                Font codeF(df, std::max(9.2f, 9.8f * s), ds, UnitPoint);
                std::wstring code = ui::Upper(kz::W(kzl::kCodes[kzl::g_lang]).substr(0, 2));
                g.DrawString(code.c_str(), -1, &codeF, RectF(lxBtn, ctrlY, lw, ctrlH), &sfCenter, &textBr);
                g_hitZones.push_back({HIT_BTN_LANG, RectF(lxBtn, ctrlY, lw, ctrlH)});

                // Download / Update popover trigger button (immediately left of TR pill)
                updBtnX = lxBtn - 8.0f * s - updBtnW;
                float uhv = g_animUi.GetHover(HIT_BTN_UPD_POP);
                bool uActive = g_updPopOpen || hasUpdBadge;
                SolidBrush uBg(Color(255,
                    static_cast<BYTE>(uActive ? 36 + 10 * uhv : 25 + 12 * uhv),
                    static_cast<BYTE>(uActive ? 33 + 10 * uhv : 29 + 12 * uhv),
                    static_cast<BYTE>(uActive ? 28 + 10 * uhv : 38 + 16 * uhv)));
                Pen uBd(hasUpdBadge ? ui::kGold : Color(255, static_cast<BYTE>(50 + 26 * uhv), static_cast<BYTE>(56 + 26 * uhv), static_cast<BYTE>(72 + 30 * uhv)), 1.0f);
                ui::FillRound(g, updBtnX, ctrlY, updBtnW, ctrlH, 7.0f * s, uBg);
                ui::StrokeRound(g, updBtnX, ctrlY, updBtnW, ctrlH, 7.0f * s, uBd);
                Pen dlPen(hasUpdBadge ? ui::kGold : (g_updPopOpen ? ui::kText : ui::kSub), 1.65f * s);
                dlPen.SetLineCap(LineCapRound, LineCapRound, DashCapFlat);
                dlPen.SetLineJoin(LineJoinRound);
                ui::DownloadIcon(g, updBtnX + updBtnW * 0.5f, ctrlY + ctrlH * 0.5f, 6.4f * s, dlPen);
                if (hasUpdBadge) {
                    SolidBrush dotGlow(Color(95, 238, 168, 76));
                    g.FillEllipse(&dotGlow, updBtnX + updBtnW - 9.0f * s, ctrlY - 2.0f * s, 10.0f * s, 10.0f * s);
                    g.FillEllipse(&goldBr, updBtnX + updBtnW - 7.0f * s, ctrlY, 6.0f * s, 6.0f * s);
                }
                g_hitZones.push_back({HIT_BTN_UPD_POP, RectF(updBtnX, ctrlY, updBtnW, ctrlH)});
            }

            // Bottom utility bar (GitHub + Discord + readable version info)
            {
                REAL fY = sh - footBarH;
                SolidBrush fBg(Color(255, 13, 15, 21));
                g.FillRectangle(&fBg, 0.0f, fY, sw, footBarH);
                SolidBrush fLine(Color(255, 32, 37, 49));
                g.FillRectangle(&fLine, 0.0f, fY, sw, 1.0f);

                REAL rH = 30.0f * s, ry = fY + (footBarH - rH) * 0.5f, rx = 22.0f * s;
                float ghv = g_animUi.GetHover(HIT_BTN_GITHUB);
                Color gBgC(255, static_cast<BYTE>(26 + 12 * ghv), static_cast<BYTE>(30 + 12 * ghv), static_cast<BYTE>(39 + 16 * ghv));
                Color gBdC(255, static_cast<BYTE>(48 + 24 * ghv), static_cast<BYTE>(54 + 24 * ghv), static_cast<BYTE>(69 + 28 * ghv));
                SolidBrush gBg(gBgC); Pen gBd(gBdC, 1.0f);
                ui::FillRound(g, rx, ry, 34.0f * s, rH, 7.5f * s, gBg);
                ui::StrokeRound(g, rx, ry, 34.0f * s, rH, 7.5f * s, gBd);
                ui::GitHubIcon(g, rx + 17.0f * s, ry + rH * 0.5f, 8.0f * s, Color(255, 230, 234, 242), gBgC);
                g_hitZones.push_back({HIT_BTN_GITHUB, RectF(rx, ry, 34.0f * s, rH)});

                ui::DiscordBtn(g, HIT_BTN_DISCORD, rx + 44.0f * s, ry, 114.0f * s, rH, L"Discord", s);

                Font fMeta(bf, std::max(9.2f, 9.6f * s), bs, UnitPoint);
                std::wstring rightInfo = L"Kozmos Launcher v" + kzpk::InstalledVersion(g_baseDir, KOZMOS_VERSION) + L"  \u2022  VODKA " + (kz::S.updInstalled.empty() ? std::wstring(L"0.8.1-kozmos4") : kz::S.updInstalled);
                g.DrawString(rightInfo.c_str(), -1, &fMeta, RectF(sw - 420.0f * s, fY, 398.0f * s, footBarH), &sfRightMid, &subBr);
            }

            // ================= FULL-WIDTH MAIN CONTENT AREA =================
            const REAL padX = 28.0f * s;
            const REAL padY = 18.0f * s;
            const float pageOff = (1.0f - kzfx::EaseOutCubic(g_animUi.pageAnim)) * 9.0f * s;
            const REAL px = padX;
            const REAL py = topBarH + padY + pageOff;
            const REAL pw = sw - padX * 2.0f;
            const REAL ph = sh - topBarH - footBarH - padY * 2.0f;

            if (g_uiState == UI_SETTINGS) {
                DrawSettings(g, px, py, pw, ph, s);
            } else if (g_navPage == NAV_MODS) {
                DrawModsCatalog(g, px, py, pw, ph, s);
            } else if (g_navPage == NAV_ONLINE) {
                // ================= ONLINE / TR RP (OYNA-PARITY HERO + 2-COLUMN WORKSPACE) =================
                const ui::AccentTheme& th = ui::Theme();
                const REAL gap = 16.0f * s;
                const REAL heroH = std::max(268.0f * s, std::min(316.0f * s, ph * 0.48f));
                const bool srvOn = kzon::S.serverRunning;

                // Top Full-Width GTA VI Hero Banner (cached for silky 60+ FPS, matching OYNA!)
                {
                    EnsureHeroCache(static_cast<int>(pw + 0.5f), static_cast<int>(heroH + 0.5f));
                    GraphicsPath clip; ui::RoundPath(clip, px, py, pw, heroH, 12.0f * s);
                    GraphicsState st = g.Save();
                    g.SetClip(&clip);
                    if (g_heroCache) {
                        g.SetInterpolationMode(InterpolationModeBilinear);
                        g.DrawImage(g_heroCache, px, py, pw, heroH);
                    } else {
                        SolidBrush fbHero(Color(255, 14, 17, 24));
                        g.FillRectangle(&fbHero, px, py, pw, heroH);
                    }
                    // Subtle dark gradient scrim for razor-sharp white text & buttons
                    LinearGradientBrush scrim(PointF(px, py), PointF(px, py + heroH),
                        Color(45, 8, 12, 18), Color(172, 8, 12, 18));
                    g.FillRectangle(&scrim, px, py, pw, heroH);
                    g.Restore(st);
                    Pen heroRim(Color(255, 50, 58, 76), 1.0f);
                    ui::StrokeRound(g, px, py, pw, heroH, 12.0f * s, heroRim);

                    REAL lx = px + 34.0f * s, ly = py + 24.0f * s;
                    Font metaBold(df, std::max(9.4f, 9.8f * s), ds, UnitPoint);

                    // Top-Left Pill 1: Server Status (generous width, never clipped!)
                    const wchar_t* stTxt = srvOn
                        ? L"Sunucu \u00C7evrimi\u00E7i  \u2022  UDP 30120"
                        : (kzon::S.serverReady ? L"Sunucu Haz\u0131r (Kapal\u0131)" : L"Yerel Sunucu Kurulu De\u011Fil");
                    Color stCol = srvOn ? ui::kGreen : (kzon::S.serverReady ? ui::kGold : Color(255, 232, 92, 92));
                    REAL stW = ui::TextW(g, stTxt, metaBold) + 42.0f * s;
                    SolidBrush stBg(Color(215, 13, 18, 25));
                    Pen stBd(ui::A(stCol, 195), 1.0f);
                    ui::FillRound(g, lx, ly, stW, 26.0f * s, 13.0f * s, stBg);
                    ui::StrokeRound(g, lx, ly, stW, 26.0f * s, 13.0f * s, stBd);
                    SolidBrush stDot(stCol);
                    g.FillEllipse(&stDot, lx + 11.0f * s, ly + 9.5f * s, 7.0f * s, 7.0f * s);
                    SolidBrush stTxtBr(stCol);
                    g.DrawString(stTxt, -1, &metaBold, RectF(lx + 24.0f * s, ly, stW - 30.0f * s, 26.0f * s), &sfLeftMid, &stTxtBr);

                    // Top-Left Pill 2: Client Ready Badge
                    REAL p2X = lx + stW + 10.0f * s;
                    const wchar_t* clTxt = kzon::S.clientReady ? L"FasterMP \u0130stemci Haz\u0131r" : L"\u0130stemci Eksik";
                    Color clCol = kzon::S.clientReady ? ui::kGreen : Color(255, 232, 92, 92);
                    REAL clW = ui::TextW(g, clTxt, metaBold) + 40.0f * s;
                    SolidBrush clBg(Color(215, 14, 18, 26));
                    Pen clBd(Color(200, 66, 76, 98), 1.0f);
                    ui::FillRound(g, p2X, ly, clW, 26.0f * s, 13.0f * s, clBg);
                    ui::StrokeRound(g, p2X, ly, clW, 26.0f * s, 13.0f * s, clBd);
                    SolidBrush clDot(clCol);
                    g.FillEllipse(&clDot, p2X + 11.0f * s, ly + 9.5f * s, 7.0f * s, 7.0f * s);
                    g.DrawString(clTxt, -1, &metaBold, RectF(p2X + 24.0f * s, ly, clW - 30.0f * s, 26.0f * s), &sfLeftMid, &textBr);

                    // Top-Right Pill: RP Version
                    std::wstring verMeta = L"Kozmos TR RP v3.4  \u2022  FasterMP";
                    REAL vpW = ui::TextW(g, verMeta, metaBold) + 28.0f * s;
                    REAL vpX = px + pw - vpW - 24.0f * s;
                    SolidBrush vpBg(Color(212, 11, 14, 21));
                    Pen vpBd(Color(190, 64, 72, 94), 1.0f);
                    ui::FillRound(g, vpX, ly, vpW, 26.0f * s, 13.0f * s, vpBg);
                    ui::StrokeRound(g, vpX, ly, vpW, 26.0f * s, 13.0f * s, vpBd);
                    g.DrawString(verMeta.c_str(), -1, &metaBold, RectF(vpX, ly, vpW, 26.0f * s), &sfCenter, &textBr);

                    // Headline + Subtitle (matching OYNA typography)
                    Font hTitle(df, 36.0f * s, ds, UnitPoint);
                    Font hSub(bf, std::max(11.0f, 11.6f * s), bs, UnitPoint);
                    REAL midY = py + heroH * 0.31f;
                    ui::Text(g, L"Kozmos TR Roleplay", hTitle, lx, midY, textBr);
                    ui::Text(g, ui::Ellipsize(g, L"3B cam i\u00E7i telefon, ger\u00E7ek girilebilir evler, Sahibinden.tr ve ba\u011F\u0131ms\u0131z \u00E7ok oyunculu RP", hSub, pw * 0.62f),
                             hSub, lx, midY + 56.0f * s, subBr);

                    // Action Row: Primary Orange CTA + Ghost Server Controls
                    REAL by = py + heroH - 76.0f * s, bh = 52.0f * s, bx = lx;
                    ui::PrimaryBtn(g, HIT_ONL_PLAY, bx, by, 224.0f * s, bh, L"\u25B6  RP'ye Ba\u011Flan", s, true, true);
                    bx += 238.0f * s;
                    ui::GhostBtn(g, HIT_ONL_SRV_TOGGLE, bx, by + 2.0f * s, 174.0f * s, bh - 4.0f * s,
                                 srvOn ? T(L"Sunucuyu Durdur") : T(L"Sunucuyu Ba\u015Flat"), s, srvOn);
                    bx += 186.0f * s;
                    ui::GhostBtn(g, HIT_ONL_SRV_DIR, bx, by + 2.0f * s, 154.0f * s, bh - 4.0f * s,
                                 T(L"Sunucu Klas\u00F6r\u00FC"), s);

                    if (!kzon::S.statusMsg.empty()) {
                        REAL msgMaxW = std::max(160.0f * s, (px + pw - 26.0f * s) - (bx + 168.0f * s));
                        Font msgF(bf, std::max(9.6f, 10.0f * s), bs, UnitPoint);
                        SolidBrush msgBr(th.bright);
                        g.DrawString(ui::Ellipsize(g, kzon::S.statusMsg, msgF, msgMaxW).c_str(), -1, &msgF,
                                     RectF(bx + 168.0f * s, by + 2.0f * s, msgMaxW, bh - 4.0f * s), &sfRightMid, &msgBr);
                    }
                }

                // Bottom 2-Column Workspace (exact OYNA proportions)
                const REAL rowY = py + heroH + gap;
                const REAL rowH = ph - heroH - gap;
                const REAL leftW = (pw - gap) * 0.56f;
                const REAL rightW = pw - gap - leftW;
                const REAL rx = px + leftW + gap;

                Font cHeadF(df, 14.0f * s, ds, UnitPoint);
                Font linkF(df, std::max(9.8f, 10.2f * s), ds, UnitPoint);
                Font rowNameF(df, std::max(10.8f, 11.2f * s), ds, UnitPoint);
                Font rowSubF(bf, std::max(9.8f, 10.2f * s), bs, UnitPoint);
                SolidBrush whiteBr(Color(255, 255, 255, 255));

                const REAL keysH = std::min(108.0f * s, std::max(92.0f * s, rowH * 0.36f));
                const REAL accessH = rowH - keysH - gap;

                // Left Top: Erişim Modu (Ağ)
                {
                    ui::GlassCard(g, px, rowY, leftW, accessH, 11.0f * s);
                    ui::Text(g, L"Eri\u015Fim Modu (A\u011F)", cHeadF, px + 24.0f * s, rowY + 16.0f * s, textBr);
                    g.DrawString(L"UDP 30120 (TLS)", -1, &linkF,
                                 RectF(px + leftW - 180.0f * s, rowY + 15.0f * s, 156.0f * s, 24.0f * s), &sfRightMid, &goldBr);

                    const wchar_t* whoLabels[3] = {L"Sadece Ben (Yerel)", L"Arkada\u015Flar (Davet)", L"Herkese A\u00E7\u0131k"};
                    const int whoIds[3] = {HIT_ONL_WHO_HOME, HIT_ONL_WHO_FRIENDS, HIT_ONL_WHO_ALL};
                    REAL wGap = 10.0f * s;
                    REAL wW = (leftW - 48.0f * s - wGap * 2.0f) / 3.0f;
                    REAL wH = 42.0f * s;
                    REAL wy = rowY + 52.0f * s;
                    for (int i = 0; i < 3; ++i) {
                        bool act = (kzon::S.whoMode == i);
                        float whv = g_animUi.GetHover(whoIds[i]);
                        REAL wx = px + 24.0f * s + i * (wW + wGap);
                        if (act) {
                            LinearGradientBrush wb(PointF(wx, wy), PointF(wx + wW, wy + wH), ui::A(th.top, 225), ui::A(th.bot, 225));
                            ui::FillRound(g, wx, wy, wW, wH, 8.0f * s, wb);
                            Pen wp(ui::A(th.bright, 225), 1.0f);
                            ui::StrokeRound(g, wx, wy, wW, wH, 8.0f * s, wp);
                        } else {
                            SolidBrush wb(Color(255, static_cast<BYTE>(22 + 12 * whv), static_cast<BYTE>(26 + 12 * whv), static_cast<BYTE>(36 + 16 * whv)));
                            Pen wp(Color(255, static_cast<BYTE>(48 + 22 * whv), static_cast<BYTE>(56 + 22 * whv), static_cast<BYTE>(72 + 26 * whv)), 1.0f);
                            ui::FillRound(g, wx, wy, wW, wH, 8.0f * s, wb);
                            ui::StrokeRound(g, wx, wy, wW, wH, 8.0f * s, wp);
                        }
                        Font wf(df, 10.2f * s, ds, UnitPoint);
                        g.DrawString(whoLabels[i], -1, &wf, RectF(wx + 4.0f * s, wy, wW - 8.0f * s, wH), &sfCenter, act ? &whiteBr : &subBr);
                        g_hitZones.push_back({whoIds[i], RectF(wx, wy, wW, wH)});
                    }

                    const wchar_t* whoDesc = (kzon::S.whoMode == 0)
                        ? L"Yaln\u0131zca bu bilgisayar ve ev a\u011F\u0131ndakiler ba\u011Flanabilir. Yerel test ve geli\u015Ftirme i\u00E7in g\u00FCvenli mod."
                        : (kzon::S.whoMode == 1)
                        ? L"Sunucu konsolunda 'invite' yazarak ald\u0131\u011F\u0131n kodla sadece arkada\u015Flar\u0131n kat\u0131l\u0131r; genel listede g\u00F6r\u00FCnmez."
                        : L"Sunucu genel FasterMP / F8 listesinde herkese g\u00F6r\u00FCn\u00FCr (7/24 yay\u0131n i\u00E7in ayr\u0131 Linux VPS \u00F6nerilir).";
                    StringFormat sfWrap; sfWrap.SetTrimming(StringTrimmingEllipsisWord);
                    REAL descY = wy + wH + 14.0f * s;
                    g.DrawString(whoDesc, -1, &rowSubF,
                                 RectF(px + 24.0f * s, descY, leftW - 48.0f * s, std::max(28.0f * s, accessH - (descY - rowY) - 12.0f * s)),
                                 &sfWrap, &subBr);
                }

                // Left Bottom: RP Kısayolları (identical to OYNA keycap strip)
                {
                    REAL ky = rowY + accessH + gap;
                    ui::GlassCard(g, px, ky, leftW, keysH, 11.0f * s);
                    ui::Text(g, L"RP K\u0131sayollar\u0131", cHeadF, px + 24.0f * s, ky + 14.0f * s, textBr);
                    struct KC { const wchar_t* key; const wchar_t* lbl; };
                    const KC kcs[6] = {
                        {L"\u2191", L"3B Telefon"}, {L"F6", L"H\u0131zl\u0131 Bar"}, {L"E", L"Etkile\u015Fim"},
                        {L"G", L"\u0130lan"}, {L"T", L"Sohbet"}, {L"F8", L"Sunucular"}
                    };
                    REAL kx = px + 24.0f * s;
                    REAL kMid = ky + keysH * 0.65f;
                    REAL kGap = 12.0f * s;
                    for (int i = 0; i < 6; ++i) {
                        REAL kw = ui::TextW(g, kcs[i].key, linkF) + 18.0f * s;
                        REAL lw = ui::TextW(g, kcs[i].lbl, rowSubF) + 8.0f * s;
                        if (kx + kw + lw > px + leftW - 18.0f * s) break;
                        REAL drawn = ui::Keycap(g, kcs[i].key, kx, kMid, s);
                        kx += drawn + 6.0f * s;
                        ui::Text(g, kcs[i].lbl, rowSubF, kx, kMid - rowSubF.GetHeight(&g) * 0.5f - 0.5f, subBr);
                        kx += ui::TextW(g, kcs[i].lbl, rowSubF) + kGap;
                    }
                }

                // Right Column: Sunucu & Sistem Özeti (matching OYNA right card)
                {
                    ui::GlassCard(g, rx, rowY, rightW, rowH, 11.0f * s);
                    ui::Text(g, L"Sunucu & Sistem \u00D6zeti", cHeadF, rx + 24.0f * s, rowY + 16.0f * s, textBr);
                    g.DrawString(L"SQLite Kal\u0131c\u0131", -1, &linkF,
                                 RectF(rx + rightW - 160.0f * s, rowY + 15.0f * s, 136.0f * s, 24.0f * s), &sfRightMid, &goldBr);

                    struct KV { const wchar_t* k; std::wstring v; Color col; };
                    const KV kvs[5] = {
                        {L"Sunucu Ad\u0131", kzon::S.serverName, ui::kText},
                        {L"Anti-Cheat", L"Aktif \u2022 Harici Mod Engelli", ui::kGreen},
                        {L"3B Telefon", L"Sahibinden \u2022 Galeri \u2022 Banka", th.bright},
                        {L"M\u00FClk & Ekonomi", L"10 Ev \u2022 5 Arsa \u2022 12 Ara\u00E7", ui::kText},
                        {L"Ses & Sohbet", L"Opus Yak\u0131nl\u0131k (N) \u2022 T", ui::kSub},
                    };
                    REAL ky = rowY + 54.0f * s;
                    REAL avail = std::max(160.0f * s, rowH - 96.0f * s);
                    REAL krH = std::min(44.0f * s, avail / 5.0f);
                    for (int i = 0; i < 5; ++i) {
                        if (i > 0) {
                            SolidBrush ln(Color(255, 32, 37, 49));
                            g.FillRectangle(&ln, rx + 24.0f * s, ky, rightW - 48.0f * s, 1.0f);
                        }
                        g.DrawString(kvs[i].k, -1, &rowSubF, RectF(rx + 24.0f * s, ky, rightW * 0.42f, krH), &sfLeftMid, &subBr);
                        SolidBrush vb(kvs[i].col);
                        g.DrawString(ui::Ellipsize(g, kvs[i].v, rowNameF, rightW * 0.56f - 24.0f * s).c_str(), -1, &rowNameF,
                                     RectF(rx + rightW * 0.40f, ky, rightW * 0.60f - 24.0f * s, krH), &sfRightMid, &vb);
                        ky += krH;
                    }

                    REAL fY = rowY + rowH - 30.0f * s;
                    g.DrawString(L"/telefon  \u00B7  /sahibinden  \u00B7  /galeri  \u00B7  /meslek  \u00B7  /evfoto",
                                 -1, &rowSubF, RectF(rx + 18.0f * s, fY - 2.0f * s, rightW - 36.0f * s, 22.0f * s), &sfCenter, &dimBr);
                }
            } else if (g_navPage == NAV_ANASAYFA) {
                // ================= ANASAYFA: RELEASE NOTES + YOUTUBE DUBLAJ =================
                const REAL gap = 18.0f * s;
                const REAL leftW = (pw - gap) * 0.54f;
                const REAL rightW = pw - gap - leftW;
                const REAL rx = px + leftW + gap;

                Font titleF(df, 21.0f * s, ds, UnitPoint);
                Font subF(bf, std::max(10.0f, 10.4f * s), bs, UnitPoint);
                Font cardHeadF(df, 13.6f * s, ds, UnitPoint);
                Font itemHeadF(df, 11.4f * s, ds, UnitPoint);
                Font bodyF(bf, std::max(9.8f, 10.2f * s), bs, UnitPoint);
                const ui::AccentTheme& th = ui::Theme();

                // Left: v1.1.0 Update Notes Card
                ui::GlassCard(g, px, py, leftW, ph, 11.0f * s);
                REAL pad = 26.0f * s;
                REAL ly = py + pad;
                ui::Text(g, T(L"Kozmos v1.1.1 Yenilikler"), titleF, px + pad, ly - 2.0f * s, textBr);
                ui::Text(g, T(L"G\u00FCncelleme notlar\u0131 ve son geli\u015Ftirmeler"), subF, px + pad, ly + 33.0f * s, subBr);
                ly += 66.0f * s;

                struct Note { const wchar_t* tag; const wchar_t* head; const wchar_t* desc; Color col; };
                const Note notes[4] = {
                    {L"\u00C7EK\u0130RDEK", L"Kozmos \u00C7ekirdek 0.8.1-kozmos4",
                     L"F10 canl\u0131 FPS s\u0131n\u0131r\u0131 (30\u2013120 FPS), h\u0131zl\u0131 s\u00FCr\u00FC\u015F tak\u0131lma giderimi, MFG Backspace kapatma ve T\u00FCrk\u00E7e shader uyar\u0131lar\u0131 eklendi.",
                     th.bright},
                    {L"TOPLULUK", L"Canl\u0131 Topluluk, Yan\u0131tlar & \u00C7eviri",
                     L"Benzersiz hesap, mesaj/yan\u0131t payla\u015F\u0131m\u0131, anl\u0131k dil \u00E7evirisi, sunucu i\u00E7i k\u00FCf\u00FCr/reklam/link korumas\u0131 ve g\u00FCvenli GM denetimi aktif.",
                     Color(255, 108, 172, 255)},
                    {L"POL\u0130S MODU", L"Tamamen T\u00FCrk\u00E7e Telsiz & Yeni Sistemler",
                     L"T\u00FCm telsiz tepkileri, MDT ve diyaloglar T\u00FCrk\u00E7e; sa\u011F banket \u00E7evirmesi, otomatik duba barikat\u0131, \"Buraya \u00C7ek / Beni Takip Et\" ve bireysel ekip sevki.",
                     ui::kGreen},
                    {L"ONLINE & ARAY\u00DCZ", L"Yeni ONLINE Ekran\u0131, 3B Telefon & FasterMP",
                     L"OYNA ile ayn\u0131 kalitede yeni ONLINE / TR RP aray\u00FCz\u00FC, FasterMP istemci paketi, Linux --online deste\u011Fi ve 3B telefon Sahibinden.tr iyile\u015Ftirmeleri.",
                     ui::kGold}
                };
                for (int i = 0; i < 4; ++i) {
                    REAL ch = std::max(92.0f * s, (ph - (ly - py) - pad - 36.0f * s) * 0.25f);
                    SolidBrush nb(Color(255, 17, 20, 28));
                    Pen np(Color(255, 36, 42, 56), 1.0f);
                    ui::FillRound(g, px + pad, ly, leftW - pad * 2.0f, ch, 9.0f * s, nb);
                    ui::StrokeRound(g, px + pad, ly, leftW - pad * 2.0f, ch, 9.0f * s, np);
                    SolidBrush bar(notes[i].col);
                    ui::FillRound(g, px + pad + 12.0f * s, ly + 14.0f * s, 3.5f * s, ch - 28.0f * s, 1.8f * s, bar);
                    Font tagF(df, 8.8f * s, ds, UnitPoint);
                    SolidBrush tb(notes[i].col);
                    ui::Text(g, T(notes[i].tag), tagF, px + pad + 26.0f * s, ly + 10.0f * s, tb);
                    ui::Text(g, ui::Ellipsize(g, T(notes[i].head), itemHeadF, leftW - pad * 2.0f - 40.0f * s), itemHeadF, px + pad + 26.0f * s, ly + 28.0f * s, textBr);
                    StringFormat sfNote; sfNote.SetTrimming(StringTrimmingEllipsisWord);
                    g.DrawString(T(notes[i].desc), -1, &bodyF,
                                 RectF(px + pad + 26.0f * s, ly + 50.0f * s, leftW - pad * 2.0f - 40.0f * s, ch - 56.0f * s),
                                 &sfNote, &subBr);
                    ly += ch + 12.0f * s;
                }

                // Right Top: YouTube Turkish Dubbing Video Card (cached!)
                REAL ytH = std::min(rightW * 0.5625f, ph * 0.50f);
                {
                    float yhv = g_animUi.GetHover(HIT_HOME_YT_VIDEO);
                    EnsureYtCache(static_cast<int>(rightW + 0.5f), static_cast<int>(ytH + 0.5f));
                    GraphicsPath clip; ui::RoundPath(clip, rx, py, rightW, ytH, 11.0f * s);
                    GraphicsState st = g.Save();
                    g.SetClip(&clip);
                    if (g_ytCache) {
                        g.SetInterpolationMode(InterpolationModeBilinear);
                        g.DrawImage(g_ytCache, rx, py, rightW, ytH);
                    } else {
                        SolidBrush fb(Color(255, 22, 26, 36));
                        g.FillRectangle(&fb, rx, py, rightW, ytH);
                    }
                    if (yhv > 0.02f) {
                        SolidBrush lift(Color(static_cast<BYTE>(20.0f * yhv), 255, 255, 255));
                        g.FillRectangle(&lift, rx, py, rightW, ytH);
                    }
                    // Centered YouTube play button pill
                    REAL pW = (68.0f + 6.0f * yhv) * s, pH = (48.0f + 4.0f * yhv) * s;
                    REAL pcx = rx + rightW * 0.5f, pcy = py + ytH * 0.42f;
                    SolidBrush ytBg(Color(static_cast<BYTE>(228 + 27 * yhv), 232, 34, 34));
                    ui::FillRound(g, pcx - pW * 0.5f, pcy - pH * 0.5f, pW, pH, 12.0f * s, ytBg);
                    SolidBrush wb(Color(255, 255, 255, 255));
                    ui::PlayIcon(g, pcx + 2.0f * s, pcy, 12.0f * s, wb);
                    // Video caption (guaranteed no clipping via Ellipsize)
                    REAL capMaxW = rightW - 40.0f * s;
                    ui::Text(g, ui::Ellipsize(g, T(L"GTA VI T\u00FCrk\u00E7e Dublaj & Canl\u0131 Oynan\u0131\u015F"), cardHeadF, capMaxW),
                             cardHeadF, rx + 20.0f * s, py + ytH - 54.0f * s, textBr);
                    ui::Text(g, ui::Ellipsize(g, T(L"YouTube'da izlemek i\u00E7in t\u0131kla  \u2022  @kozmoslaunchers"), subF, capMaxW),
                             subF, rx + 20.0f * s, py + ytH - 29.0f * s, subBr);
                    g.Restore(st);
                    Pen ytRim(yhv > 0.05f ? Color(255, 255, 92, 92) : Color(255, 50, 58, 74), 1.2f);
                    ui::StrokeRound(g, rx, py, rightW, ytH, 11.0f * s, ytRim);
                    g_hitZones.push_back({HIT_HOME_YT_VIDEO, RectF(rx, py, rightW, ytH)});
                }

                // Right Middle: Action Row (Authentic Red YouTube Button + Discord)
                REAL actY = py + ytH + 14.0f * s;
                REAL halfW = (rightW - 12.0f * s) * 0.5f;
                ui::YouTubeBtn(g, HIT_HOME_YT_CHANNEL, rx, actY, halfW, 42.0f * s, T(L"YouTube Kanal\u0131"), s);
                ui::DiscordBtn(g, HIT_BTN_DISCORD, rx + halfW + 12.0f * s, actY, halfW, 42.0f * s, T(L"Discord Sunucusu"), s);

                // Right Bottom: Dublaj Project Status Card
                REAL dubY = actY + 56.0f * s;
                REAL dubH = std::max(120.0f * s, ph - (dubY - py));
                ui::GlassCard(g, rx, dubY, rightW, dubH, 11.0f * s);
                REAL dPad = 22.0f * s;
                g.FillEllipse(&greenBr, rx + dPad, dubY + dPad + 5.0f * s, 8.0f * s, 8.0f * s);
                ui::Text(g, T(L"T\u00FCrk\u00E7e Dublaj Projesi"), cardHeadF, rx + dPad + 16.0f * s, dubY + dPad - 2.0f * s, textBr);
                g.DrawString(T(L"Ana hik\u00E2ye ara sahneleri ve sinematikler i\u00E7in T\u00FCrk\u00E7e seslendirme \u00E7al\u0131\u015Fmalar\u0131 s\u00FCr\u00FCyor. Yeni b\u00F6l\u00FCmler YouTube ve Discord \u00FCzerinden payla\u015F\u0131l\u0131r."),
                             -1, &bodyF, RectF(rx + dPad, dubY + dPad + 30.0f * s, rightW - dPad * 2.0f, dubH - dPad - 40.0f * s), nullptr, &subBr);
            } else if (g_navPage == NAV_TOPLULUK) {
                // ================= TOPLULUK: TWITTER/X TARZI AKIŞ + SAĞ KENAR ÇUBUĞU =================
                g_replyDelMap.clear();
                const REAL gap = 16.0f * s;
                const REAL railW = std::min(316.0f * s, (pw - gap) * 0.30f);
                const REAL feedW = pw - gap - railW;
                const REAL fx = px;
                const REAL rx = px + feedW + gap;
                const ui::AccentTheme& th = ui::Theme();

                Font titleF(df, 19.0f * s, ds, UnitPoint);
                Font cardHeadF(df, 12.6f * s, ds, UnitPoint);
                Font nameF(df, 10.8f * s, ds, UnitPoint);
                Font bodyF(bf, std::max(9.8f, 10.3f * s), bs, UnitPoint);
                Font metaF(bf, std::max(8.6f, 9.0f * s), bs, UnitPoint);
                Font inF(bf, std::max(9.8f, 10.3f * s), bs, UnitPoint);
                Font gmF(df, 8.0f * s, ds, UnitPoint);
                bool caretOn = ((GetTickCount64() / 450) % 2) == 0;
                SolidBrush hdrDiv(Color(255, 34, 40, 54));
                SolidBrush threadLineBr(Color(255, 44, 52, 68));

                auto drawGmBadge = [&](REAL bx, REAL by) -> REAL {
                    REAL gmW = 32.0f * s, gmH = 17.0f * s;
                    LinearGradientBrush gmBg(PointF(bx, by), PointF(bx + gmW, by + gmH),
                                             Color(255, 232, 92, 38), Color(255, 194, 38, 62));
                    Pen gmBd(Color(255, 255, 209, 102), 1.0f);
                    ui::FillRound(g, bx, by, gmW, gmH, 4.5f * s, gmBg);
                    ui::StrokeRound(g, bx, by, gmW, gmH, 4.5f * s, gmBd);
                    g.DrawString(L"GM", -1, &gmF, RectF(bx, by, gmW, gmH), &sfCenter, &textBr);
                    return gmW;
                };

                // ---------------- LEFT MAIN COLUMN: TIMELINE + INLINE COMPOSER ----------------
                ui::GlassCard(g, fx, py, feedW, ph, 11.0f * s);
                REAL fPad = 20.0f * s;
                REAL hdrH = 56.0f * s;
                ui::Text(g, T(L"Topluluk Ak\u0131\u015F\u0131"), titleF, fx + fPad, py + 13.0f * s, textBr);

                wchar_t statBuf[80]{};
                swprintf(statBuf, 80, T(L"%d \u00FCye \u2022 %d mesaj"), kzcom::S.totalUsers, kzcom::S.totalPosts);
                REAL stW = ui::TextW(g, statBuf, metaF) + 20.0f * s;
                REAL refW = 86.0f * s;
                REAL stX = fx + feedW - fPad - refW - 10.0f * s - stW;
                SolidBrush pillBg(Color(255, 16, 19, 27));
                Pen pillBd(Color(255, 44, 51, 66), 1.0f);
                ui::FillRound(g, stX, py + 15.0f * s, stW, 26.0f * s, 13.0f * s, pillBg);
                ui::StrokeRound(g, stX, py + 15.0f * s, stW, 26.0f * s, 13.0f * s, pillBd);
                g.DrawString(statBuf, -1, &metaF, RectF(stX, py + 15.0f * s, stW, 26.0f * s), &sfCenter, &subBr);

                ui::GhostBtn(g, HIT_COM_REFRESH, fx + feedW - fPad - refW, py + 13.0f * s, refW, 30.0f * s,
                             kzcom::S.loading ? L"..." : T(L"Yenile"), s);
                g.FillRectangle(&hdrDiv, fx, py + hdrH, feedW, 1.0f);

                // Inline composer at top of main timeline
                REAL curTopY = py + hdrH + 1.0f;
                if (kzcom::S.loggedIn) {
                    REAL compH = 122.0f * s;
                    REAL avSzC = 38.0f * s;
                    SolidBrush avBrC(kzcom::AvatarColor(kzcom::S.avatarColor));
                    g.FillEllipse(&avBrC, fx + fPad, curTopY + 14.0f * s, avSzC, avSzC);
                    std::wstring iniC = kzcom::S.username.empty() ? L"K" : ui::Upper(kzcom::S.username.substr(0, 1));
                    g.DrawString(iniC.c_str(), -1, &nameF, RectF(fx + fPad, curTopY + 14.0f * s, avSzC, avSzC), &sfCenter, &textBr);

                    REAL bxC = fx + fPad + avSzC + 14.0f * s;
                    REAL bwC = feedW - fPad * 2.0f - avSzC - 14.0f * s;
                    REAL boxHC = 62.0f * s;
                    bool fPost = (kzcom::S.focusField == 3);
                    SolidBrush inBgC(Color(255, 11, 14, 20));
                    Pen pBdC(fPost ? th.bright : Color(255, 42, 48, 64), fPost ? 1.4f : 1.0f);
                    ui::FillRound(g, bxC, curTopY + 12.0f * s, bwC, boxHC, 9.0f * s, inBgC);
                    ui::StrokeRound(g, bxC, curTopY + 12.0f * s, bwC, boxHC, 9.0f * s, pBdC);
                    if (kzcom::S.inPost.empty() && !fPost) {
                        g.DrawString(T(L"Toplulukla bir \u015Fey payla\u015F..."), -1, &inF,
                                     RectF(bxC + 12.0f * s, curTopY + 21.0f * s, bwC - 24.0f * s, boxHC - 16.0f * s), nullptr, &dimBr);
                    } else {
                        std::wstring pDisp = kzcom::S.inPost + ((fPost && caretOn) ? L"|" : L"");
                        g.DrawString(pDisp.c_str(), -1, &inF,
                                     RectF(bxC + 12.0f * s, curTopY + 20.0f * s, bwC - 24.0f * s, boxHC - 14.0f * s), nullptr, &textBr);
                    }
                    g_hitZones.push_back({HIT_COM_IN_POST, RectF(bxC, curTopY + 12.0f * s, bwC, boxHC)});

                    REAL barY = curTopY + 12.0f * s + boxHC + 8.0f * s;
                    REAL btnW = 104.0f * s, btnH = 32.0f * s;
                    REAL btnX = bxC + bwC - btnW;
                    ui::PrimaryBtn(g, HIT_COM_POST_GO, btnX, barY, btnW, btnH,
                                   kzcom::S.busy ? T(L"G\u00F6nderiliyor...") : T(L"Payla\u015F"), s, false, !kzcom::S.busy);

                    wchar_t cBuf[32]{};
                    swprintf(cBuf, 32, L"%d / 280", static_cast<int>(kzcom::S.inPost.size()));
                    g.DrawString(cBuf, -1, &metaF, RectF(btnX - 80.0f * s, barY, 70.0f * s, btnH), &sfRightMid, &dimBr);

                    if (!kzcom::S.statusMsg.empty()) {
                        SolidBrush stBr(kzcom::S.statusIsErr ? ui::kRed : ui::kGreen);
                        g.DrawString(ui::Ellipsize(g, kzcom::S.statusMsg, metaF, bwC - btnW - 86.0f * s).c_str(),
                                     -1, &metaF, RectF(bxC, barY, bwC - btnW - 86.0f * s, btnH), &sfLeftMid, &stBr);
                    }
                    curTopY += compH;
                    g.FillRectangle(&hdrDiv, fx, curTopY, feedW, 1.0f);
                    curTopY += 1.0f;
                } else {
                    REAL banH = 44.0f * s;
                    SolidBrush banBg(Color(255, 16, 20, 29));
                    g.FillRectangle(&banBg, fx + 1.0f, curTopY, feedW - 2.0f, banH);
                    g.DrawString(T(L"Mesaj yazmak i\u00E7in sa\u011Fdan giri\u015F yap."), -1, &metaF,
                                 RectF(fx + fPad, curTopY, feedW - fPad * 2.0f, banH), &sfLeftMid, &dimBr);
                    curTopY += banH;
                    g.FillRectangle(&hdrDiv, fx, curTopY, feedW, 1.0f);
                    curTopY += 1.0f;
                }

                REAL listX = fx + fPad;
                REAL listY = curTopY;
                REAL listW = feedW - fPad * 2.0f - 10.0f * s;
                REAL listH = std::max(80.0f * s, (py + ph - 8.0f * s) - listY);

                if (kzcom::S.posts.empty()) {
                    std::wstring emptyTxt = kzcom::S.loading
                        ? T(L"Topluluk ak\u0131\u015F\u0131 y\u00FCkleniyor...")
                        : T(L"Hen\u00FCz mesaj yok. \u0130lk mesaj\u0131 sen payla\u015F!");
                    g.DrawString(emptyTxt.c_str(), -1, &bodyF, RectF(listX, listY, listW, listH * 0.7f), &sfCenter, &dimBr);
                    kzcom::S.scrollMax = 0;
                    kzcom::S.scrollY = 0;
                } else {
                    // Measure dynamic heights including nested replies & inline reply box
                    std::vector<REAL> postHeights(kzcom::S.posts.size(), 0.0f);
                    std::vector<std::vector<REAL>> replyHeights(kzcom::S.posts.size());
                    REAL totalH = 0.0f;
                    const REAL avSzP = 38.0f * s;
                    const REAL bodyLeftOff = avSzP + 12.0f * s;
                    const REAL bwTxt = std::max(120.0f * s, listW - bodyLeftOff);
                    const REAL repIndent = bodyLeftOff;
                    const REAL repAv = 26.0f * s;
                    const REAL repBodyW = std::max(100.0f * s, listW - repIndent - repAv - 10.0f * s - 56.0f * s);
                    const REAL replyBoxH = 44.0f * s;

                    for (size_t i = 0; i < kzcom::S.posts.size(); ++i) {
                        const kzcom::Post& pp = kzcom::S.posts[i];
                        const std::wstring& actText = (pp.showTranslated && !pp.translatedBody.empty()) ? pp.translatedBody : pp.body;
                        RectF mr{};
                        g.MeasureString(actText.c_str(), -1, &bodyF, RectF(0.0f, 0.0f, bwTxt, 400.0f * s), &mr);
                        REAL h = 14.0f * s + 22.0f * s + std::max(20.0f * s, mr.Height + 6.0f * s) + 34.0f * s + 12.0f * s;

                        replyHeights[i].resize(pp.replies.size(), 0.0f);
                        for (size_t j = 0; j < pp.replies.size(); ++j) {
                            RectF rmr{};
                            g.MeasureString(pp.replies[j].body.c_str(), -1, &bodyF, RectF(0.0f, 0.0f, repBodyW, 300.0f * s), &rmr);
                            REAL rh = std::max(44.0f * s, 22.0f * s + rmr.Height + 12.0f * s);
                            replyHeights[i][j] = rh;
                            h += rh + 4.0f * s;
                        }
                        if (kzcom::S.loggedIn && kzcom::S.replyTargetPostId == pp.id) {
                            h += replyBoxH + 10.0f * s;
                        }
                        postHeights[i] = h;
                        totalH += h;
                    }
                    kzcom::S.scrollMax = std::max(0, static_cast<int>(totalH - listH + 4.0f));
                    kzcom::S.scrollY = std::max(0, std::min(kzcom::S.scrollY, kzcom::S.scrollMax));

                    GraphicsState clipSt = g.Save();
                    g.SetClip(RectF(fx + 2.0f * s, listY, feedW - 4.0f * s, listH));
                    REAL cyCur = listY - static_cast<REAL>(kzcom::S.scrollY);
                    for (size_t i = 0; i < kzcom::S.posts.size(); ++i) {
                        const kzcom::Post& pst = kzcom::S.posts[i];
                        REAL ch = postHeights[i];
                        if (cyCur + ch >= listY && cyCur <= listY + listH) {
                            bool postIsGm = (pst.role == L"gm" || pst.role == L"admin");
                            if (postIsGm) {
                                SolidBrush gmTint(Color(34, 232, 118, 34));
                                g.FillRectangle(&gmTint, fx + 1.0f, cyCur, feedW - 2.0f, ch);
                            }

                            REAL avX = listX;
                            REAL avY = cyCur + 14.0f * s;
                            // Thread vertical connector line if replies or inline reply composer present
                            if (!pst.replies.empty() || (kzcom::S.loggedIn && kzcom::S.replyTargetPostId == pst.id)) {
                                g.FillRectangle(&threadLineBr, avX + avSzP * 0.5f - 1.0f, avY + avSzP + 6.0f * s,
                                                2.0f, std::max(10.0f * s, ch - avSzP - 28.0f * s));
                            }

                            SolidBrush avBr(kzcom::AvatarColor(pst.avatarColor));
                            g.FillEllipse(&avBr, avX, avY, avSzP, avSzP);
                            std::wstring ini = pst.username.empty() ? L"?" : ui::Upper(pst.username.substr(0, 1));
                            g.DrawString(ini.c_str(), -1, &nameF, RectF(avX, avY, avSzP, avSzP), &sfCenter, &textBr);

                            REAL bxTxt = listX + bodyLeftOff;
                            ui::Text(g, L"@" + pst.username, nameF, bxTxt, cyCur + 13.0f * s, textBr);
                            REAL uW = ui::TextW(g, L"@" + pst.username, nameF);
                            REAL metaX = bxTxt + uW + 8.0f * s;
                            if (postIsGm) {
                                metaX += drawGmBadge(metaX, cyCur + 14.0f * s) + 8.0f * s;
                            }
                            ui::Text(g, L"\u2022  " + kzcom::FormatAgo(pst.createdAt), metaF, metaX, cyCur + 15.0f * s, dimBr);

                            if (pst.mine) {
                                int delId = HIT_COM_DEL_BASE + static_cast<int>(i);
                                REAL dW = 46.0f * s, dH = 22.0f * s;
                                REAL dx = listX + listW - dW, dy = cyCur + 11.0f * s;
                                float dhv = g_animUi.GetHover(delId);
                                SolidBrush db(Color(static_cast<BYTE>(34 + 62 * dhv), 224, 86, 98));
                                ui::FillRound(g, dx, dy, dW, dH, 6.0f * s, db);
                                g.DrawString(T(L"Sil"), -1, &metaF, RectF(dx, dy, dW, dH), &sfCenter, &redBr);
                                if (dy + dH > listY && dy < listY + listH) {
                                    g_hitZones.push_back({delId, RectF(dx, dy, dW, dH)});
                                }
                            }

                            const std::wstring& shownBody = (pst.showTranslated && !pst.translatedBody.empty()) ? pst.translatedBody : pst.body;
                            RectF mrBody{};
                            g.MeasureString(shownBody.c_str(), -1, &bodyF, RectF(0.0f, 0.0f, bwTxt, 400.0f * s), &mrBody);
                            REAL bH = std::max(20.0f * s, mrBody.Height + 6.0f * s);
                            g.DrawString(shownBody.c_str(), -1, &bodyF,
                                         RectF(bxTxt, cyCur + 36.0f * s, bwTxt, bH), nullptr, &subBr);

                            // Action row: Like | Reply | Translate
                            REAL actY = cyCur + 36.0f * s + bH + 4.0f * s;
                            REAL actH = 24.0f * s;
                            int lkId = HIT_COM_LIKE_BASE + static_cast<int>(i);
                            float lhv = g_animUi.GetHover(lkId);
                            wchar_t lkTxt[32]{};
                            swprintf(lkTxt, 32, L"\u2665 %d", pst.likes);
                            REAL lkW = std::max(54.0f * s, ui::TextW(g, lkTxt, metaF) + 18.0f * s);
                            SolidBrush lb(pst.likedByMe ? Color(60, 232, 92, 114) : Color(static_cast<BYTE>(20 + 45 * lhv), 255, 255, 255));
                            ui::FillRound(g, bxTxt, actY, lkW, actH, 12.0f * s, lb);
                            SolidBrush ltBr(pst.likedByMe ? Color(255, 255, 136, 156) : ui::kSub);
                            g.DrawString(lkTxt, -1, &metaF, RectF(bxTxt, actY, lkW, actH), &sfCenter, &ltBr);
                            if (actY + actH > listY && actY < listY + listH) {
                                g_hitZones.push_back({lkId, RectF(bxTxt, actY, lkW, actH)});
                            }

                            // Reply button
                            int rpOpenId = HIT_COM_REPLY_OPEN_BASE + static_cast<int>(i);
                            float rhv = g_animUi.GetHover(rpOpenId);
                            bool rpOpen = (kzcom::S.replyTargetPostId == pst.id);
                            wchar_t rpTxt[64]{};
                            if (pst.replies.empty()) swprintf(rpTxt, 64, L"%ls", T(L"Yan\u0131tla"));
                            else swprintf(rpTxt, 64, L"%ls (%d)", T(L"Yan\u0131tla"), static_cast<int>(pst.replies.size()));
                            REAL rpW = ui::TextW(g, rpTxt, metaF) + 20.0f * s;
                            REAL rpX = bxTxt + lkW + 8.0f * s;
                            SolidBrush rpb(rpOpen ? Color(56, th.top.GetR(), th.top.GetG(), th.top.GetB())
                                                  : Color(static_cast<BYTE>(20 + 45 * rhv), 255, 255, 255));
                            ui::FillRound(g, rpX, actY, rpW, actH, 12.0f * s, rpb);
                            SolidBrush rptBr(rpOpen ? th.bright : ui::kSub);
                            g.DrawString(rpTxt, -1, &metaF, RectF(rpX, actY, rpW, actH), &sfCenter, &rptBr);
                            if (actY + actH > listY && actY < listY + listH) {
                                g_hitZones.push_back({rpOpenId, RectF(rpX, actY, rpW, actH)});
                            }

                            // Translate button
                            int trId = HIT_COM_TRANS_BASE + static_cast<int>(i);
                            float thv = g_animUi.GetHover(trId);
                            std::wstring trLbl = pst.translating ? T(L"\u00C7evriliyor...")
                                               : (pst.showTranslated ? T(L"Orijinali G\u00F6ster") : T(L"\u00C7evir"));
                            REAL trW = ui::TextW(g, trLbl, metaF) + 20.0f * s;
                            REAL trX = rpX + rpW + 8.0f * s;
                            SolidBrush trB(pst.showTranslated ? Color(52, 48, 116, 238)
                                                              : Color(static_cast<BYTE>(20 + 45 * thv), 255, 255, 255));
                            ui::FillRound(g, trX, actY, trW, actH, 12.0f * s, trB);
                            SolidBrush trTxtBr(pst.showTranslated ? Color(255, 168, 206, 255) : ui::kSub);
                            g.DrawString(trLbl.c_str(), -1, &metaF, RectF(trX, actY, trW, actH), &sfCenter, &trTxtBr);
                            if (!pst.translating && actY + actH > listY && actY < listY + listH) {
                                g_hitZones.push_back({trId, RectF(trX, actY, trW, actH)});
                            }
                            if (pst.showTranslated && !pst.translatedFrom.empty() && !pst.translatedTo.empty()) {
                                std::wstring langBadge = ui::Upper(pst.translatedFrom) + L" \u2192 " + ui::Upper(pst.translatedTo);
                                ui::Text(g, langBadge, metaF, trX + trW + 10.0f * s, actY + 4.0f * s, dimBr);
                            }

                            // Nested replies (Twitter/X thread style)
                            REAL ryCur = actY + actH + 8.0f * s;
                            for (size_t j = 0; j < pst.replies.size(); ++j) {
                                const kzcom::Reply& rp = pst.replies[j];
                                REAL rH = replyHeights[i][j];
                                bool repIsGm = (rp.role == L"gm" || rp.role == L"admin");
                                REAL rX = listX + repIndent;
                                SolidBrush rBg(Color(255, repIsGm ? 24 : 18, repIsGm ? 22 : 21, repIsGm ? 30 : 30));
                                Pen rBd(repIsGm ? Color(255, 118, 92, 46) : Color(255, 34, 40, 54), 1.0f);
                                ui::FillRound(g, rX, ryCur, listW - repIndent, rH, 8.0f * s, rBg);
                                ui::StrokeRound(g, rX, ryCur, listW - repIndent, rH, 8.0f * s, rBd);

                                SolidBrush ravBr(kzcom::AvatarColor(rp.avatarColor));
                                g.FillEllipse(&ravBr, rX + 10.0f * s, ryCur + 9.0f * s, repAv, repAv);
                                std::wstring rIni = rp.username.empty() ? L"?" : ui::Upper(rp.username.substr(0, 1));
                                g.DrawString(rIni.c_str(), -1, &metaF, RectF(rX + 10.0f * s, ryCur + 9.0f * s, repAv, repAv), &sfCenter, &textBr);

                                REAL rtX = rX + 10.0f * s + repAv + 10.0f * s;
                                ui::Text(g, L"@" + rp.username, metaF, rtX, ryCur + 8.0f * s, textBr);
                                REAL ruW = ui::TextW(g, L"@" + rp.username, metaF);
                                REAL rmX = rtX + ruW + 6.0f * s;
                                if (repIsGm) {
                                    rmX += drawGmBadge(rmX, ryCur + 6.0f * s) + 6.0f * s;
                                }
                                ui::Text(g, L"\u2022 " + kzcom::FormatAgo(rp.createdAt), metaF, rmX, ryCur + 8.0f * s, dimBr);

                                if (rp.mine && g_replyDelMap.size() < 500) {
                                    int rDelIdx = static_cast<int>(g_replyDelMap.size());
                                    g_replyDelMap.push_back({pst.id, rp.id});
                                    int rDelId = HIT_COM_REPLY_DEL_BASE + rDelIdx;
                                    REAL rdW = 40.0f * s, rdH = 20.0f * s;
                                    REAL rdx = listX + listW - rdW - 8.0f * s, rdy = ryCur + 7.0f * s;
                                    float rdhv = g_animUi.GetHover(rDelId);
                                    SolidBrush rdb(Color(static_cast<BYTE>(32 + 60 * rdhv), 224, 86, 98));
                                    ui::FillRound(g, rdx, rdy, rdW, rdH, 5.0f * s, rdb);
                                    g.DrawString(T(L"Sil"), -1, &metaF, RectF(rdx, rdy, rdW, rdH), &sfCenter, &redBr);
                                    if (rdy + rdH > listY && rdy < listY + listH) {
                                        g_hitZones.push_back({rDelId, RectF(rdx, rdy, rdW, rdH)});
                                    }
                                }
                                g.DrawString(rp.body.c_str(), -1, &bodyF,
                                             RectF(rtX, ryCur + 24.0f * s, repBodyW, rH - 28.0f * s), nullptr, &subBr);
                                ryCur += rH + 4.0f * s;
                            }

                            // Inline reply composer
                            if (kzcom::S.loggedIn && kzcom::S.replyTargetPostId == pst.id) {
                                REAL rX = listX + repIndent;
                                REAL rTotW = listW - repIndent;
                                REAL sendW = 74.0f * s, cancelW = 62.0f * s;
                                REAL inW = std::max(100.0f * s, rTotW - sendW - cancelW - 14.0f * s);
                                REAL rInH = 34.0f * s;
                                REAL rInY = ryCur + 4.0f * s;
                                bool fRep = (kzcom::S.focusField == 4);
                                SolidBrush ribg(Color(255, 11, 14, 20));
                                Pen ribd(fRep ? th.bright : Color(255, 48, 55, 72), fRep ? 1.4f : 1.0f);
                                ui::FillRound(g, rX, rInY, inW, rInH, 8.0f * s, ribg);
                                ui::StrokeRound(g, rX, rInY, inW, rInH, 8.0f * s, ribd);
                                if (kzcom::S.inReply.empty() && !fRep) {
                                    g.DrawString(T(L"Yan\u0131t\u0131n\u0131 yaz..."), -1, &inF,
                                                 RectF(rX + 10.0f * s, rInY, inW - 20.0f * s, rInH), &sfLeftMid, &dimBr);
                                } else {
                                    std::wstring rDisp = kzcom::S.inReply + ((fRep && caretOn) ? L"|" : L"");
                                    g.DrawString(rDisp.c_str(), -1, &inF,
                                                 RectF(rX + 10.0f * s, rInY, inW - 20.0f * s, rInH), &sfLeftMid, &textBr);
                                }
                                if (rInY + rInH > listY && rInY < listY + listH) {
                                    g_hitZones.push_back({HIT_COM_REPLY_IN, RectF(rX, rInY, inW, rInH)});
                                    ui::PrimaryBtn(g, HIT_COM_REPLY_SEND, rX + inW + 7.0f * s, rInY, sendW, rInH, T(L"G\u00F6nder"), s, false, !kzcom::S.busy);
                                    ui::GhostBtn(g, HIT_COM_REPLY_CANCEL, rX + inW + 7.0f * s + sendW + 7.0f * s, rInY, cancelW, rInH, T(L"\u0130ptal"), s);
                                }
                            }

                            // Hairline separator between timeline posts
                            g.FillRectangle(&hdrDiv, fx, cyCur + ch - 1.0f, feedW, 1.0f);
                        }
                        cyCur += ch;
                    }
                    g.Restore(clipSt);

                    if (kzcom::S.scrollMax > 0) {
                        REAL sbX = fx + feedW - 10.0f * s;
                        REAL thumbH = std::max(30.0f * s, listH * (listH / totalH));
                        REAL thumbY = listY + (listH - thumbH) * (static_cast<REAL>(kzcom::S.scrollY) / static_cast<REAL>(kzcom::S.scrollMax));
                        SolidBrush trk(Color(255, 26, 30, 42));
                        SolidBrush thm(Color(255, 76, 86, 110));
                        ui::FillRound(g, sbX, listY + 4.0f * s, 5.0f * s, listH - 8.0f * s, 2.5f * s, trk);
                        ui::FillRound(g, sbX, thumbY, 5.0f * s, thumbH, 2.5f * s, thm);
                    }
                }

                // ---------------- SLIM RIGHT SIDEBAR: PROFILE / AUTH + RULES ----------------
                REAL pad = 18.0f * s;
                REAL iw = railW - pad * 2.0f;
                REAL topCardH = 0.0f;
                if (!kzcom::S.loggedIn) {
                    REAL authH = 356.0f * s;
                    topCardH = authH;
                    ui::GlassCard(g, rx, py, railW, authH, 11.0f * s);
                    REAL ly = py + pad;
                    ui::Text(g, T(L"Kozmos Topluluk"), cardHeadF, rx + pad, ly, textBr);
                    ly += 24.0f * s;
                    ui::Text(g, T(L"Tek benzersiz kullan\u0131c\u0131 ad\u0131yla kat\u0131l"), metaF, rx + pad, ly, subBr);
                    ly += 24.0f * s;

                    REAL segW = (iw - 8.0f * s) * 0.5f, segH = 34.0f * s;
                    const int sIds[2] = {HIT_COM_TAB_LOGIN, HIT_COM_TAB_REG};
                    const wchar_t* sLbl[2] = {L"Giri\u015F Yap", L"Hesap Olu\u015Ftur"};
                    for (int k = 0; k < 2; ++k) {
                        REAL sx = rx + pad + k * (segW + 8.0f * s);
                        bool on = ((k == 1) == kzcom::S.regMode);
                        SolidBrush sb(on ? th.top : ui::kSurface);
                        Pen sp(on ? th.rim : ui::kBorder, 1.0f);
                        ui::FillRound(g, sx, ly, segW, segH, 8.0f * s, sb);
                        ui::StrokeRound(g, sx, ly, segW, segH, 8.0f * s, sp);
                        g.DrawString(T(sLbl[k]), -1, &metaF, RectF(sx, ly, segW, segH), &sfCenter, on ? &textBr : &subBr);
                        g_hitZones.push_back({sIds[k], RectF(sx, ly, segW, segH)});
                    }
                    ly += segH + 16.0f * s;

                    ui::Text(g, T(L"KULLANICI ADI"), metaF, rx + pad, ly, dimBr);
                    ly += 19.0f * s;
                    bool fUser = (kzcom::S.focusField == 1);
                    SolidBrush inBg(Color(255, 11, 13, 19));
                    Pen uBd(fUser ? th.bright : Color(255, 48, 55, 72), fUser ? 1.5f : 1.0f);
                    REAL inH = 38.0f * s;
                    ui::FillRound(g, rx + pad, ly, iw, inH, 8.0f * s, inBg);
                    ui::StrokeRound(g, rx + pad, ly, iw, inH, 8.0f * s, uBd);
                    std::wstring uDisp = kzcom::S.inUser + ((fUser && caretOn) ? L"|" : L"");
                    if (!uDisp.empty()) {
                        g.DrawString(uDisp.c_str(), -1, &inF, RectF(rx + pad + 12.0f * s, ly, iw - 24.0f * s, inH), &sfLeftMid, &textBr);
                    }
                    g_hitZones.push_back({HIT_COM_IN_USER, RectF(rx + pad, ly, iw, inH)});
                    ly += inH + 12.0f * s;

                    ui::Text(g, T(L"\u015E\u0130FRE"), metaF, rx + pad, ly, dimBr);
                    ly += 19.0f * s;
                    bool fPass = (kzcom::S.focusField == 2);
                    Pen pBd(fPass ? th.bright : Color(255, 48, 55, 72), fPass ? 1.5f : 1.0f);
                    ui::FillRound(g, rx + pad, ly, iw, inH, 8.0f * s, inBg);
                    ui::StrokeRound(g, rx + pad, ly, iw, inH, 8.0f * s, pBd);
                    if (kzcom::S.inPass.empty() && !fPass) {
                        g.DrawString(T(L"En az 6 karakter"), -1, &inF, RectF(rx + pad + 12.0f * s, ly, iw - 24.0f * s, inH), &sfLeftMid, &dimBr);
                    } else {
                        std::wstring mask(kzcom::S.inPass.size(), L'\u2022');
                        if (fPass && caretOn) mask += L"|";
                        g.DrawString(mask.c_str(), -1, &inF, RectF(rx + pad + 12.0f * s, ly, iw - 24.0f * s, inH), &sfLeftMid, &textBr);
                    }
                    g_hitZones.push_back({HIT_COM_IN_PASS, RectF(rx + pad, ly, iw, inH)});
                    ly += inH + 10.0f * s;

                    if (!kzcom::S.statusMsg.empty()) {
                        SolidBrush stBr(kzcom::S.statusIsErr ? ui::kRed : ui::kGreen);
                        g.DrawString(kzcom::S.statusMsg.c_str(), -1, &metaF, RectF(rx + pad, ly, iw, 34.0f * s), nullptr, &stBr);
                    }
                    REAL btnY = py + authH - pad - 40.0f * s;
                    std::wstring btnLbl = kzcom::S.busy ? T(L"\u0130\u015Fleniyor...")
                                        : (kzcom::S.regMode ? T(L"Hesap Olu\u015Ftur") : T(L"Giri\u015F Yap"));
                    ui::PrimaryBtn(g, HIT_COM_AUTH_GO, rx + pad, btnY, iw, 40.0f * s, btnLbl, s, false, !kzcom::S.busy);
                } else {
                    REAL profH = 122.0f * s;
                    topCardH = profH;
                    ui::GlassCard(g, rx, py, railW, profH, 11.0f * s);
                    REAL avSz = 44.0f * s;
                    SolidBrush avBr(kzcom::AvatarColor(kzcom::S.avatarColor));
                    g.FillEllipse(&avBr, rx + pad, py + pad, avSz, avSz);
                    std::wstring ini = kzcom::S.username.empty() ? L"K" : ui::Upper(kzcom::S.username.substr(0, 1));
                    Font avF(df, 16.0f * s, ds, UnitPoint);
                    g.DrawString(ini.c_str(), -1, &avF, RectF(rx + pad, py + pad, avSz, avSz), &sfCenter, &textBr);
                    REAL tx = rx + pad + avSz + 12.0f * s;
                    bool meIsGm = (kzcom::S.role == L"gm" || kzcom::S.role == L"admin");
                    REAL tw = iw - avSz - 12.0f * s;
                    std::wstring meHandle = ui::Ellipsize(g, L"@" + kzcom::S.username, nameF, std::max(40.0f * s, tw - (meIsGm ? 40.0f * s : 0.0f)));
                    g.DrawString(meHandle.c_str(), -1, &nameF, RectF(tx, py + pad + 2.0f * s, tw, 22.0f * s), &sfLeftMid, &textBr);
                    if (meIsGm) {
                        drawGmBadge(tx + ui::TextW(g, meHandle, nameF) + 7.0f * s, py + pad + 4.0f * s);
                    }
                    g.DrawString(meIsGm ? T(L"Ba\u011Fl\u0131 \u2022 GM Yetkili") : T(L"Ba\u011Fl\u0131 \u2022 \u00DCye"), -1, &metaF,
                                 RectF(tx, py + pad + 24.0f * s, tw, 18.0f * s), &sfLeftMid, meIsGm ? &goldBr : &greenBr);
                    ui::GhostBtn(g, HIT_COM_LOGOUT, rx + pad, py + profH - pad - 32.0f * s, iw, 32.0f * s, T(L"\u00C7\u0131k\u0131\u015F"), s, true);
                }

                // Rules Card under Auth / Profile Card
                REAL rulesY = py + topCardH + gap;
                REAL rulesH = std::max(120.0f * s, ph - topCardH - gap);
                ui::GlassCard(g, rx, rulesY, railW, rulesH, 11.0f * s);
                ui::Text(g, T(L"Topluluk Kurallar\u0131"), cardHeadF, rx + pad, rulesY + 18.0f * s, textBr);
                const wchar_t* rulesTxt = T(L"\u2022 Her takma ad yaln\u0131zca bir ki\u015Fiye aittir.\r\n\u2022 K\u00FCf\u00FCr, hakaret, reklam ve link payla\u015F\u0131m\u0131 sunucuda otomatik engellenir.\r\n\u2022 Mesajlar\u0131n\u0131 t\u00FCm Kozmos oyuncular\u0131 canl\u0131 g\u00F6r\u00FCr, yan\u0131tlar ve be\u011Fenebilir.");
                StringFormat sfRules; sfRules.SetTrimming(StringTrimmingEllipsisWord);
                g.DrawString(rulesTxt, -1, &bodyF, RectF(rx + pad, rulesY + 46.0f * s, iw, rulesH - 58.0f * s), &sfRules, &subBr);
            } else if (g_navPage == NAV_SAVES) {
                // Dedicated Saves Page (2-col profile grid + right inspector)
                Font titleF(df, 22.0f * s, ds, UnitPoint);
                Font subF(bf, std::max(10.0f, 10.4f * s), bs, UnitPoint);
                Font nameF(df, 11.4f * s, ds, UnitPoint);
                Font metaF(bf, std::max(9.4f, 9.8f * s), bs, UnitPoint);
                ui::Text(g, T(L"Kay\u0131tlar"), titleF, px, py - 2.0f * s, textBr);
                ui::Text(g, T(L"Hik\u00E2ye profillerini y\u00F6net, %100 kay\u0131t y\u00FCkle veya yedek al"), subF, px, py + 32.0f * s, subBr);

                ui::PrimaryBtn(g, HIT_BTN_NEW, px + pw - 160.0f * s, py + 2.0f * s, 160.0f * s, 40.0f * s, T(L"+ Yeni Profil"), s);

                REAL by = py + 64.0f * s, bh = ph - 64.0f * s;
                REAL insW = std::min(324.0f * s, pw * 0.33f);
                REAL grW = pw - insW - 16.0f * s;
                REAL gap = 12.0f * s, cW = (grW - gap) * 0.5f, cH = 96.0f * s;
                int total = static_cast<int>(g_profiles.size());
                int rowsVis = std::max(1, static_cast<int>((bh + gap) / (cH + gap)));
                int maxScroll = std::max(0, ((total + 1) / 2) - rowsVis);
                g_savesScroll = std::max(0, std::min(g_savesScroll, maxScroll));

                for (int r = 0; r < rowsVis; ++r) {
                    for (int c = 0; c < 2; ++c) {
                        int idx = (g_savesScroll + r) * 2 + c;
                        if (idx >= total) break;
                        const ProfileInfo& p = g_profiles[idx];
                        bool sel = (idx == g_selectedIdx);
                        int hid = HIT_CARD_BASE + idx;
                        float hv = g_animUi.GetHover(hid);
                        REAL x = px + c * (cW + gap), y = by + r * (cH + gap);
                        Color bd = sel ? ui::kGold : Color(255, static_cast<BYTE>(40 + 24 * hv), static_cast<BYTE>(46 + 24 * hv), static_cast<BYTE>(58 + 28 * hv));
                        ui::GlassCard(g, x, y, cW, cH, 10.0f * s, 255, &bd);
                        g.DrawString(ui::Ellipsize(g, p.name, nameF, cW - 70.0f * s).c_str(), -1, &nameF,
                                     RectF(x + 18.0f * s, y + 14.0f * s, cW - 70.0f * s, 24.0f * s), &sfLeftMid, &textBr);
                        g.DrawString(ui::Ellipsize(g, p.subText, metaF, cW - 36.0f * s).c_str(), -1, &metaF,
                                     RectF(x + 18.0f * s, y + 40.0f * s, cW - 36.0f * s, 20.0f * s), &sfLeftMid, &subBr);
                        if (p.isActive || p.isEmpty) {
                            std::wstring bl = p.isActive ? T(L"Son Oynanan") : T(L"Yeni");
                            Font bfPill(df, std::max(8.6f, 9.0f * s), ds, UnitPoint);
                            REAL bw = ui::TextW(g, bl, bfPill) + 18.0f * s;
                            SolidBrush pb(p.isActive ? Color(36, 223, 170, 98) : Color(32, 74, 201, 134));
                            ui::FillRound(g, x + 18.0f * s, y + cH - 28.0f * s, bw, 20.0f * s, 5.5f * s, pb);
                            g.DrawString(bl.c_str(), -1, &bfPill, RectF(x + 18.0f * s, y + cH - 28.0f * s, bw, 20.0f * s), &sfCenter, p.isActive ? &goldBr : &greenBr);
                        }
                        wchar_t num[8]; swprintf(num, 8, L"%02d", idx + 1);
                        ui::Text(g, num, metaF, x + cW - 38.0f * s, y + 16.0f * s, dimBr);
                        g_hitZones.push_back({hid, RectF(x, y, cW, cH)});
                    }
                }

                // Right Inspector Card
                REAL ix = px + grW + 16.0f * s;
                ui::GlassCard(g, ix, by, insW, bh, 11.0f * s);
                const ProfileInfo* selP = (g_selectedIdx >= 0 && g_selectedIdx < total) ? &g_profiles[g_selectedIdx] : nullptr;
                REAL ipad = 22.0f * s, iy = by + ipad;
                ui::Eyebrow(g, selP && selP->isActive ? T(L"SON OYNANAN") : T(L"SE\u00C7\u0130L\u0130 PROF\u0130L"), ix + ipad, iy, s, false);
                iy += 24.0f * s;
                Font bigP(df, 16.5f * s, ds, UnitPoint);
                ui::Text(g, ui::Ellipsize(g, selP ? selP->name : L"-", bigP, insW - ipad * 2), bigP, ix + ipad, iy, textBr);
                iy += 32.0f * s;
                ui::Text(g, ui::Ellipsize(g, selP ? selP->subText : L"", metaF, insW - ipad * 2), metaF, ix + ipad, iy, subBr);
                iy += 34.0f * s;
                if (selP) {
                    ui::PrimaryBtn(g, HIT_BTN_CONT, ix + ipad, iy, insW - ipad * 2, 44.0f * s, selP->isEmpty ? T(L"Ba\u015Flat") : T(L"Devam Et"), s, true);
                    iy += 54.0f * s;
                    if (total > 1) {
                        ui::GhostBtn(g, HIT_BTN_DEL, ix + ipad, iy, insW - ipad * 2, 38.0f * s, T(L"Profili Sil"), s, true);
                        iy += 48.0f * s;
                    }
                }
                SolidBrush dv(Color(255, 36, 42, 56));
                g.FillRectangle(&dv, ix + ipad, iy, insW - ipad * 2, 1.0f);
                iy += 16.0f * s;
                auto actBtn = [&](int id, const wchar_t* lbl) {
                    ui::GhostBtn(g, id, ix + ipad, iy, insW - ipad * 2, 38.0f * s, T(lbl), s);
                    iy += 46.0f * s;
                };
                actBtn(HIT_BTN_FIND, L"%100 Kay\u0131t Y\u00FCkle / Kald\u0131r");
                actBtn(HIT_SAVES_BACKUP, L"H\u0131zl\u0131 Yedek Al");
                actBtn(HIT_SAVES_RESTORE, L"Yedekten Geri Y\u00FCkle");
                actBtn(HIT_BTN_SAVES_DIR, L"Kay\u0131t Klas\u00F6r\u00FCn\u00FC A\u00E7");
            } else {
                // ================= OYNA PAGE: AUTHENTIC GTA VI HERO + CLEAN CARDS =================
                const REAL gap = 16.0f * s;
                const REAL heroH = std::max(268.0f * s, std::min(316.0f * s, ph * 0.48f));
                int total = static_cast<int>(g_profiles.size());
                const ProfileInfo* p = (g_selectedIdx >= 0 && g_selectedIdx < total) ? &g_profiles[g_selectedIdx] : nullptr;
                std::wstring curV = kzpk::InstalledVersion(g_baseDir, KOZMOS_VERSION);
                std::wstring coreV = kz::S.updInstalled.empty() ? std::wstring(L"0.8.1-kozmos4") : kz::S.updInstalled;

                // Top Full-Width GTA VI Hero Banner (cached for silky 60+ FPS!)
                {
                    EnsureHeroCache(static_cast<int>(pw + 0.5f), static_cast<int>(heroH + 0.5f));
                    GraphicsPath clip; ui::RoundPath(clip, px, py, pw, heroH, 12.0f * s);
                    GraphicsState st = g.Save();
                    g.SetClip(&clip);
                    if (g_heroCache) {
                        g.SetInterpolationMode(InterpolationModeBilinear);
                        g.DrawImage(g_heroCache, px, py, pw, heroH);
                    } else {
                        SolidBrush fbHero(Color(255, 14, 17, 24));
                        g.FillRectangle(&fbHero, px, py, pw, heroH);
                    }
                    g.Restore(st);
                    Pen heroRim(Color(255, 50, 58, 76), 1.0f);
                    ui::StrokeRound(g, px, py, pw, heroH, 12.0f * s, heroRim);

                    REAL lx = px + 34.0f * s, ly = py + 24.0f * s;
                    Font metaBold(df, std::max(9.4f, 9.8f * s), ds, UnitPoint);

                    // Left status badge pill ("• Hazır")
                    std::wstring hTxt = T(L"Haz\u0131r");
                    REAL hW = ui::TextW(g, hTxt, metaBold) + 34.0f * s;
                    SolidBrush stBg(Color(215, 13, 18, 25));
                    Pen stBd(Color(195, 56, 146, 98), 1.0f);
                    ui::FillRound(g, lx, ly, hW, 26.0f * s, 13.0f * s, stBg);
                    ui::StrokeRound(g, lx, ly, hW, 26.0f * s, 13.0f * s, stBd);
                    g.FillEllipse(&greenBr, lx + 11.0f * s, ly + 9.5f * s, 7.0f * s, 7.0f * s);
                    g.DrawString(hTxt.c_str(), -1, &metaBold, RectF(lx + 22.0f * s, ly, hW - 28.0f * s, 26.0f * s), &sfLeftMid, &textBr);

                    // Last session FPS pill (generous padding, centered, never clipped!)
                    if (kz::S.lastPlayFps > 0) {
                        REAL rxP = lx + hW + 10.0f * s;
                        wchar_t fBuf[64]{};
                        swprintf(fBuf, 64, T(L"Son Oturum: ~%d temel FPS"), kz::S.lastPlayFps);
                        REAL fW = ui::TextW(g, fBuf, metaBold) + 44.0f * s;
                        SolidBrush fBg(Color(215, 14, 18, 26));
                        Pen fBd(Color(200, 66, 76, 98), 1.0f);
                        ui::FillRound(g, rxP, ly, fW, 26.0f * s, 13.0f * s, fBg);
                        ui::StrokeRound(g, rxP, ly, fW, 26.0f * s, 13.0f * s, fBd);
                        g.DrawString(fBuf, -1, &metaBold, RectF(rxP, ly, fW, 26.0f * s), &sfCenter, &textBr);
                    }

                    // Top-right version pill over dark backdrop (100% readable!)
                    std::wstring verMeta = L"VODKA " + coreV + L"  \u2022  Kozmos v" + curV;
                    Font verPillF(df, std::max(9.2f, 9.6f * s), ds, UnitPoint);
                    REAL vpW = ui::TextW(g, verMeta, verPillF) + 28.0f * s;
                    REAL vpX = px + pw - vpW - 24.0f * s;
                    SolidBrush vpBg(Color(212, 11, 14, 21));
                    Pen vpBd(Color(190, 64, 72, 94), 1.0f);
                    ui::FillRound(g, vpX, ly, vpW, 26.0f * s, 13.0f * s, vpBg);
                    ui::StrokeRound(g, vpX, ly, vpW, 26.0f * s, 13.0f * s, vpBd);
                    g.DrawString(verMeta.c_str(), -1, &verPillF, RectF(vpX, ly, vpW, 26.0f * s), &sfCenter, &textBr);

                    // Title + subtitle
                    Font hTitle(df, 36.0f * s, ds, UnitPoint);
                    Font hSub(bf, std::max(11.0f, 11.6f * s), bs, UnitPoint);
                    std::wstring title = ui::Ellipsize(g, p ? p->name : std::wstring(T(L"Yeni Hik\u00E2ye")), hTitle, pw * 0.50f);
                    REAL midY = py + heroH * 0.31f;
                    ui::Text(g, title, hTitle, lx, midY, textBr);
                    std::wstring sub = p ? p->subText : std::wstring(T(L"Yeni hik\u00E2ye ba\u015Flat veya mevcut bir kay\u0131t se\u00E7"));
                    ui::Text(g, ui::Ellipsize(g, sub, hSub, pw * 0.50f), hSub, lx, midY + 58.0f * s, subBr);

                    // Action row: Commanding Kanit Italic Split Play Button + Secondary buttons
                    REAL by = py + heroH - 76.0f * s, bh = 52.0f * s, bx = lx;
                    playBtnX = bx; playBtnY = by;
                    std::wstring pl = (p && !p->isEmpty) ? T(L"Devam Et") : T(L"Ba\u015Flat");
                    ui::SplitPlayBtn(g, HIT_BTN_CONT, HIT_BTN_PLAY_MENU, bx, by, 196.0f * s, 46.0f * s, bh, pl, s, g_playMenuOpen);
                    bx += playBtnTotalW + 14.0f * s;
                    ui::GhostBtn(g, HIT_BTN_NEW, bx, by + 2.0f * s, 152.0f * s, bh - 4.0f * s, T(L"Yeni Hik\u00E2ye"), s);
                    bx += 164.0f * s;
                    ui::GhostBtn(g, HIT_NAV_SAVES, bx, by + 2.0f * s, 132.0f * s, bh - 4.0f * s, T(L"Kay\u0131tlar"), s);
                }

                // Inline Full-Width Left-to-Right Shader Prep Strip (directly beneath hero banner!)
                const float prepOpen = kzfx::EaseOutQuart(g_animUi.prepBarAnim);
                const REAL prepH = 62.0f * s * prepOpen;
                const REAL prepGap = (prepOpen > 0.02f) ? (12.0f * s * prepOpen) : 0.0f;
                if (prepOpen > 0.02f) {
                    int pDone = 0, pTotal = 0, pFiles = 0, pEta = -1;
                    double pRate = 0.0;
                    std::wstring pPhase;
                    g_prep.EnsureLock();
                    EnterCriticalSection(&g_prep.cs);
                    pDone = g_prep.done; pTotal = g_prep.total;
                    pFiles = g_prep.filesScanned; pRate = g_prep.ratePerSec; pEta = g_prep.etaSec;
                    pPhase = g_prep.phaseText;
                    LeaveCriticalSection(&g_prep.cs);

                    REAL sy = py + heroH + 10.0f * s * prepOpen;
                    float pct = (pTotal > 0) ? kzfx::Clamp01(static_cast<float>(pDone) / static_cast<float>(pTotal)) : 0.0f;
                    int pctInt = static_cast<int>(pct * 100.0f + 0.5f);
                    const ui::AccentTheme& th = ui::Theme();

                    GraphicsState pClipSt = g.Save();
                    g.SetClip(RectF(px, sy, pw, prepH));
                    ui::GlassCard(g, px, sy, pw, std::max(4.0f, prepH), 10.0f * s);
                    if (prepOpen > 0.35f) {
                        Font pLblF(df, 10.2f * s, ds, UnitPoint);
                        Font pMetaF(bf, 9.4f * s, bs, UnitPoint);
                        wchar_t pctBuf[24]{};
                        swprintf(pctBuf, 24, pTotal > 0 ? L"%d%%" : L"...", pctInt);
                        SolidBrush accBr(th.bright);
                        ui::Text(g, pctBuf, pLblF, px + 18.0f * s, sy + 11.0f * s, accBr);

                        std::wstring headTxt = pPhase.empty() ? T(L"Shader'lar haz\u0131rlan\u0131yor...") : T(pPhase.c_str());
                        wchar_t cntBuf[96]{};
                        if (pTotal > 0) swprintf(cntBuf, 96, L"  \u2022  %d / %d shader", pDone, pTotal);
                        else swprintf(cntBuf, 96, L"  \u2022  %d %ls", pFiles, T(L"dosya tarand\u0131"));
                        if (pEta > 60) { wchar_t eb[40]{}; swprintf(eb, 40, L"  \u2022  ~%d dk %d sn", pEta / 60, pEta % 60); headTxt += cntBuf; headTxt += eb; }
                        else if (pEta > 0) { wchar_t eb[32]{}; swprintf(eb, 32, L"  \u2022  ~%d sn", pEta); headTxt += cntBuf; headTxt += eb; }
                        else headTxt += cntBuf;
                        (void)pRate;
                        ui::Text(g, ui::Ellipsize(g, headTxt, pMetaF, pw - 210.0f * s), pMetaF, px + 70.0f * s, sy + 12.0f * s, textBr);

                        REAL cancelW = 92.0f * s;
                        ui::GhostBtn(g, HIT_PREP_CANCEL, px + pw - cancelW - 14.0f * s, sy + (prepH - 30.0f * s) * 0.5f, cancelW, 30.0f * s, T(L"\u0130ptal"), s, true);

                        // Full-width left-to-right animated progress bar
                        REAL barX = px + 18.0f * s, barY = sy + prepH - 19.0f * s;
                        REAL barW = pw - cancelW - 46.0f * s, barH = 9.0f * s;
                        SolidBrush trk(Color(255, 16, 19, 27));
                        ui::FillRound(g, barX, barY, barW, barH, barH * 0.5f, trk);
                        GraphicsState bClip = g.Save();
                        GraphicsPath bPath; ui::RoundPath(bPath, barX, barY, barW, barH, barH * 0.5f);
                        g.SetClip(&bPath);
                        if (pTotal > 0) {
                            REAL fillW = std::max(barH, barW * pct);
                            LinearGradientBrush fillBr(PointF(barX, barY), PointF(barX + fillW, barY), th.bot, th.bright);
                            ui::FillRound(g, barX, barY, fillW, barH, barH * 0.5f, fillBr);
                            REAL swW = 110.0f * s;
                            REAL swX = barX - swW + (fillW + swW) * g_animPhase;
                            LinearGradientBrush sweep(PointF(swX, barY), PointF(swX + swW, barY),
                                                      Color(0, 255, 255, 255), Color(115, 255, 255, 255));
                            sweep.SetBlendBellShape(0.5f, 1.0f);
                            g.FillRectangle(&sweep, swX, barY, swW, barH);
                        } else {
                            REAL segW = barW * 0.28f;
                            REAL sx = barX - segW + (barW + segW) * g_animPhase;
                            LinearGradientBrush fillBr(PointF(sx, barY), PointF(sx + segW, barY), th.bot, th.bright);
                            ui::FillRound(g, sx, barY, segW, barH, barH * 0.5f, fillBr);
                        }
                        g.Restore(bClip);
                    }
                    g.Restore(pClipSt);
                }

                // Bottom 2-Column Workspace
                const REAL rowY = py + heroH + gap + prepH + prepGap;
                const REAL rowH = ph - heroH - gap - prepH - prepGap;
                const REAL leftW = (pw - gap) * 0.56f;
                const REAL rightW = pw - gap - leftW;
                const REAL rx = px + leftW + gap;

                Font cHeadF(df, 14.0f * s, ds, UnitPoint);
                Font linkF(df, std::max(9.8f, 10.2f * s), ds, UnitPoint);
                Font rowNameF(df, std::max(11.0f, 11.4f * s), ds, UnitPoint);
                Font rowSubF(bf, std::max(9.8f, 10.2f * s), bs, UnitPoint);

                // Left Top: Profiller
                const REAL keysH = std::min(108.0f * s, std::max(92.0f * s, rowH * 0.30f));
                const REAL profH = rowH - keysH - gap;
                {
                    ui::GlassCard(g, px, rowY, leftW, profH, 11.0f * s);
                    ui::Text(g, T(L"Profiller"), cHeadF, px + 24.0f * s, rowY + 16.0f * s, textBr);
                    REAL lnkW = ui::TextW(g, T(L"T\u00FCm\u00FCn\u00FC G\u00F6r"), linkF) + 12.0f * s;
                    float lhv = g_animUi.GetHover(HIT_NAV_SAVES);
                    SolidBrush lBr(lhv > 0.1f ? ui::kText : ui::kGold);
                    g.DrawString(T(L"T\u00FCm\u00FCn\u00FC G\u00F6r"), -1, &linkF,
                                 RectF(px + leftW - 24.0f * s - lnkW, rowY + 15.0f * s, lnkW, 24.0f * s), &sfRightMid, &lBr);
                    g_hitZones.push_back({HIT_NAV_SAVES, RectF(px + leftW - 24.0f * s - lnkW, rowY + 12.0f * s, lnkW, 30.0f * s)});

                    REAL pTop = rowY + 50.0f * s;
                    REAL pGap = 6.0f * s;
                    REAL availH = profH - 62.0f * s;
                    int maxShow = std::min(3, std::min(total, std::max(1, static_cast<int>((availH + pGap) / (50.0f * s + pGap)))));
                    REAL itemH = std::min(56.0f * s, (availH - pGap * std::max(0, maxShow - 1)) / std::max(1, maxShow));
                    for (int i = 0; i < maxShow; ++i) {
                        const ProfileInfo& pr = g_profiles[i];
                        bool sel = (i == g_selectedIdx);
                        int hid = HIT_CARD_BASE + i;
                        float hv = g_animUi.GetHover(hid);
                        REAL iy = pTop + i * (itemH + pGap);
                        Color bgC = sel ? Color(255, 29, 34, 46) : (hv > 0.04f ? Color(255, 25, 29, 39) : Color(0, 0, 0, 0));
                        SolidBrush ib(bgC);
                        ui::FillRound(g, px + 14.0f * s, iy, leftW - 28.0f * s, itemH, 8.0f * s, ib);
                        if (sel) {
                            Pen sp(Color(255, 58, 66, 84), 1.0f);
                            ui::StrokeRound(g, px + 14.0f * s, iy, leftW - 28.0f * s, itemH, 8.0f * s, sp);
                        }
                        REAL dotX = px + 28.0f * s;
                        if (sel) g.FillEllipse(&goldBr, dotX, iy + (itemH - 7.5f * s) * 0.5f, 7.5f * s, 7.5f * s);
                        else { SolidBrush d(Color(255, 68, 76, 92)); g.FillEllipse(&d, dotX, iy + (itemH - 6.5f * s) * 0.5f, 6.5f * s, 6.5f * s); }
                        REAL tx = px + 48.0f * s, tw = leftW - 148.0f * s;
                        g.DrawString(ui::Ellipsize(g, pr.name, rowNameF, tw).c_str(), -1, &rowNameF,
                                     RectF(tx, iy + 5.0f * s, tw, itemH * 0.48f), &sfLeftMid, &textBr);
                        g.DrawString(ui::Ellipsize(g, pr.subText, rowSubF, tw).c_str(), -1, &rowSubF,
                                     RectF(tx, iy + itemH * 0.48f, tw, itemH * 0.42f), &sfLeftMid, &subBr);
                        if (pr.isActive) {
                            g.DrawString(T(L"Aktif"), -1, &linkF,
                                         RectF(px + leftW - 92.0f * s, iy, 62.0f * s, itemH), &sfRightMid, &goldBr);
                        }
                        g_hitZones.push_back({hid, RectF(px + 14.0f * s, iy, leftW - 28.0f * s, itemH)});
                    }
                }

                // Left Bottom: Kısayollar (crisp larger keycaps)
                {
                    REAL ky = rowY + profH + gap;
                    ui::GlassCard(g, px, ky, leftW, keysH, 11.0f * s);
                    ui::Text(g, T(L"K\u0131sayollar"), cHeadF, px + 24.0f * s, ky + 14.0f * s, textBr);
                    struct KC { const wchar_t* key; const wchar_t* lbl; };
                    const KC kcs[6] = {
                        {L"F10", L"Grafik"}, {L"F3", L"Modlar"}, {L"F4", L"Men\u00FC"},
                        {L"T", L"Telsiz"}, {L"Y", L"Tablet"}, {L"Home", L"M\u00FCzik"}
                    };
                    REAL kx = px + 24.0f * s;
                    REAL kMid = ky + keysH * 0.65f;
                    REAL kGap = 14.0f * s;
                    for (int i = 0; i < 6; ++i) {
                        REAL kw = ui::TextW(g, kcs[i].key, linkF) + 18.0f * s;
                        REAL lw = ui::TextW(g, T(kcs[i].lbl), rowSubF) + 8.0f * s;
                        if (kx + kw + lw > px + leftW - 18.0f * s) break;
                        REAL drawn = ui::Keycap(g, kcs[i].key, kx, kMid, s);
                        kx += drawn + 7.0f * s;
                        ui::Text(g, T(kcs[i].lbl), rowSubF, kx, kMid - rowSubF.GetHeight(&g) * 0.5f - 0.5f, subBr);
                        kx += ui::TextW(g, T(kcs[i].lbl), rowSubF) + kGap;
                    }
                }

                // Right Column: Sistem & Kurulum card
                {
                    ui::GlassCard(g, rx, rowY, rightW, rowH, 11.0f * s);
                    ui::Text(g, T(L"Sistem & Kurulum"), cHeadF, rx + 24.0f * s, rowY + 16.0f * s, textBr);
                    REAL uW = ui::TextW(g, T(L"G\u00FCncelle"), linkF) + 10.0f * s;
                    g.DrawString(T(L"G\u00FCncelle"), -1, &linkF,
                                 RectF(rx + rightW - 24.0f * s - uW, rowY + 15.0f * s, uW, 24.0f * s), &sfRightMid, &goldBr);
                    g_hitZones.push_back({HIT_BTN_UPDATE, RectF(rx + rightW - 24.0f * s - uW, rowY + 12.0f * s, uW, 30.0f * s)});

                    kzsf::Safe sfP = kzsf::Profile(kz::S.hw);
                    kz::Row* prP = kz::FindRow(kz::R_PRESET);
                    int tP = (prP && prP->sel >= 0 && prP->sel < 4) ? prP->sel : (kz::S.hw.bottleneckClass == 0 ? 0 : 2);
                    int estMB = kzsc::EstimateVramMB(tP, kz::SelVal(kz::R_RES), kz::SelVal(kz::R_TEXDETAIL), kz::SelVal(kz::R_FG), sfP.rtLow);
                    unsigned long long totMB = kz::S.hw.vramMB > 0 ? kz::S.hw.vramMB : 8192ull;
                    double rat = std::min(1.0, static_cast<double>(estMB) / static_cast<double>(totMB));

                    Font bigV(df, 19.5f * s, ds, UnitPoint);
                    wchar_t vStr[64]{}; swprintf(vStr, 64, L"%.1f / %.1f GB", estMB / 1024.0, totMB / 1024.0);
                    ui::Text(g, vStr, bigV, rx + 24.0f * s, rowY + 48.0f * s, textBr);
                    g.DrawString(T(L"Tahmini VRAM"), -1, &rowSubF,
                                 RectF(rx + 24.0f * s, rowY + 54.0f * s, rightW - 48.0f * s, 20.0f * s), &sfRightMid, &dimBr);

                    REAL barW = rightW - 48.0f * s;
                    SolidBrush trk(Color(255, 32, 37, 49));
                    ui::FillRound(g, rx + 24.0f * s, rowY + 86.0f * s, barW, 5.5f * s, 2.75f * s, trk);
                    SolidBrush fillB((rat > 0.92) ? ui::kRed : (rat > 0.78) ? ui::kGold : ui::kGreen);
                    ui::FillRound(g, rx + 24.0f * s, rowY + 86.0f * s, std::max(10.0f * s, static_cast<REAL>(barW * rat)), 5.5f * s, 2.75f * s, fillB);

                    kzsc::SimResult simP = kzsc::SimulateCurrent(kz::S.hw, tP, kz::SelVal(kz::R_RES), kz::SelVal(kz::R_UPMODE),
                                                                 kz::SelVal(kz::R_TEXDETAIL), atoi(kz::SelVal(kz::R_FPS).c_str()),
                                                                 kz::SelVal(kz::R_FG), sfP.rtLow);
                    std::string smVal = kz::SelVal(kz::R_SIMPLE_MODE);
                    std::wstring perfVal = std::wstring(T((smVal == "akicilik") ? L"Ak\u0131c\u0131l\u0131k" : (smVal == "kalite") ? L"Kalite" : L"Otomatik"))
                                         + L" \u2022 ~" + std::to_wstring(simP.estOutFps) + L" FPS";
                    bool vehOn = (kz::ReadModToggleIni(g_baseDir, L"vehicles", 0) == 1);
                    bool polOn = kz::Exists(g_baseDir + L"\\mods\\Florinida FR.dll") && (kz::ReadModToggleIni(g_baseDir, L"police", 1) != 0);
                    bool dubOn = (kz::ReadModToggleIni(g_baseDir, L"dublaj", 1) != 0);
                    const wchar_t* vehTxt = vehOn ? L"8 Modlu Ara\u00E7" : (polOn ? L"Polis & Taksi" : L"Vanilya");

                    struct KV { const wchar_t* k; const wchar_t* v; Color col; int hitId; };
                    const KV kvs[4] = {
                        {L"Performans", perfVal.c_str(), ui::Theme().bright, HIT_HOME_TOGGLE_PERF},
                        {L"Polis Modu", polOn ? L"A\u00E7\u0131k" : L"Kapal\u0131", polOn ? ui::kGreen : ui::kSub, HIT_HOME_TOGGLE_POLICE},
                        {L"Ara\u00E7 Paketi", vehTxt, ui::kText, HIT_HOME_TOGGLE_VEHICLES},
                        {L"T\u00FCrk\u00E7e Dublaj", dubOn ? L"Aktif" : L"Kapal\u0131", dubOn ? ui::kGreen : ui::kSub, HIT_HOME_TOGGLE_DUBLAJ}
                    };
                    REAL ky = rowY + 104.0f * s, krH = 36.0f * s;
                    for (int i = 0; i < 4; ++i) {
                        if (ky + krH > rowY + rowH - 86.0f * s) break;
                        if (i > 0) {
                            SolidBrush ln(Color(255, 32, 37, 49));
                            g.FillRectangle(&ln, rx + 24.0f * s, ky, rightW - 48.0f * s, 1.0f);
                        }
                        if (kvs[i].hitId != HIT_NONE) {
                            float rhv = g_animUi.GetHover(kvs[i].hitId);
                            if (rhv > 0.04f) {
                                SolidBrush hBg(Color(static_cast<BYTE>(190 * rhv), 34, 39, 53));
                                ui::FillRound(g, rx + 14.0f * s, ky + 2.0f * s, rightW - 28.0f * s, krH - 4.0f * s, 7.0f * s, hBg);
                            }
                            g_hitZones.push_back({kvs[i].hitId, RectF(rx + 14.0f * s, ky + 2.0f * s, rightW - 28.0f * s, krH - 4.0f * s)});
                        }
                        g.DrawString(T(kvs[i].k), -1, &rowSubF, RectF(rx + 24.0f * s, ky, rightW * 0.55f, krH), &sfLeftMid, &subBr);
                        SolidBrush vb(kvs[i].col);
                        g.DrawString(T(kvs[i].v), -1, &rowNameF, RectF(rx + rightW * 0.40f, ky, rightW * 0.60f - 24.0f * s, krH), &sfRightMid, &vb);
                        ky += krH;
                    }

                    REAL bH = 40.0f * s, bW = (rightW - 58.0f * s) * 0.5f, bY = rowY + rowH - 78.0f * s;
                    ui::GhostBtn(g, HIT_BTN_PROFILE_MODE, rx + 24.0f * s, bY, bW, bH, T(L"Grafik Ayarlar\u0131"), s);
                    ui::GhostBtn(g, HIT_HOME_OPEN_MODS, rx + 34.0f * s + bW, bY, bW, bH, T(L"Modlar"), s);

                    REAL fY = rowY + rowH - 30.0f * s;
                    std::wstring f1 = T(L"Kay\u0131t Klas\u00F6r\u00FC");
                    std::wstring f2 = T(L"Oyun Klas\u00F6r\u00FC");
                    REAL w1 = ui::TextW(g, f1, rowSubF);
                    REAL w2 = ui::TextW(g, f2, rowSubF);
                    REAL fx = rx + (rightW - (w1 + w2 + 24.0f * s)) * 0.5f;
                    ui::Text(g, f1, rowSubF, fx, fY, subBr);
                    g_hitZones.push_back({HIT_BTN_SAVES_DIR, RectF(fx - 4.0f * s, fY - 2.0f * s, w1 + 8.0f * s, 22.0f * s)});
                    ui::Text(g, L"\u00B7", rowSubF, fx + w1 + 10.0f * s, fY, dimBr);
                    ui::Text(g, f2, rowSubF, fx + w1 + 24.0f * s, fY, subBr);
                    g_hitZones.push_back({HIT_HOME_OPEN_GAME_DIR, RectF(fx + w1 + 20.0f * s, fY - 2.0f * s, w2 + 8.0f * s, 22.0f * s)});
                }
            }

            // ================= MODALS =================
            Font modTitleF(df, 16.0f * s, ds, UnitPoint);
            Font bodyF(bf, std::max(10.0f, 10.4f * s), bs, UnitPoint);
            SolidBrush bodyBr(ui::kSub);
            auto dimAll = [&]() {
                SolidBrush dim(Color(172, 6, 7, 10));
                g.FillRectangle(&dim, 0.0f, 0.0f, sw, sh);
                g_hitZones.clear();
            };
            if (g_uiState == UI_NEW_NAME || g_uiState == UI_CONFIRM_DEL) {
                dimAll();
                bool isNew = g_uiState == UI_NEW_NAME;
                bool show100 = isNew && Has100();
                REAL mw = 576.0f * s, mh = (isNew ? (show100 ? 356.0f : 280.0f) : 232.0f) * s, mx = (sw - mw) * 0.5f, my = (sh - mh) * 0.5f;
                ui::Panel(g, mx, my, mw, mh, s);
                REAL ix = mx + 32.0f * s, iw = mw - 64.0f * s;
                if (isNew) {
                    ui::Text(g, T(L"Yeni Hik\u00E2ye Olu\u015Ftur"), modTitleF, ix, my + 28.0f * s, textBr);
                    REAL iy = my + 108.0f * s, ih = 46.0f * s;
                    if (show100) {
                        REAL segY = my + 74.0f * s, segH = 40.0f * s, segW = (iw - 10.0f * s) * 0.5f;
                        const int ids[2] = {HIT_NEW_FRESH, HIT_NEW_100};
                        const wchar_t* labs[2] = {L"S\u0131f\u0131rdan Ba\u015Fla", L"%100 Hik\u00E2ye"};
                        Font segF(df, 10.2f * s, ds, UnitPoint);
                        for (int k = 0; k < 2; ++k) {
                            REAL sx = ix + k * (segW + 10.0f * s);
                            bool on = (k == 1) == g_newFrom100, hv = g_hoverId == ids[k];
                            if (on) {
                                const ui::AccentTheme& th = ui::Theme();
                                SolidBrush sb(th.top);
                                Pen sp(th.rim, 1.0f);
                                ui::FillRound(g, sx, segY, segW, segH, 8.0f * s, sb);
                                ui::StrokeRound(g, sx, segY, segW, segH, 8.0f * s, sp);
                                SolidBrush dt(Color(255, 255, 255, 255));
                                g.DrawString(T(labs[k]), -1, &segF, RectF(sx, segY, segW, segH), &sfCenter, &dt);
                            } else {
                                SolidBrush sb(hv ? ui::kSurfaceHi : ui::kSurface);
                                Pen sp(ui::kBorder, 1.0f);
                                ui::FillRound(g, sx, segY, segW, segH, 8.0f * s, sb);
                                ui::StrokeRound(g, sx, segY, segW, segH, 8.0f * s, sp);
                                g.DrawString(T(labs[k]), -1, &segF, RectF(sx, segY, segW, segH), &sfCenter, &subBr);
                            }
                            g_hitZones.push_back({ids[k], RectF(sx, segY, segW, segH)});
                        }
                        iy = my + 174.0f * s;
                    }
                    ui::Text(g, g_newFrom100 && show100 ? T(L"Profil ad\u0131 yaz (%100 tamamlanm\u0131\u015F hik\u00E2yeyle ba\u015Flar):")
                                                        : T(L"Profil ad\u0131 yaz (s\u0131" L"f\u0131rdan 1. g\u00F6rev ile ba\u015Flar):"),
                             bodyF, ix, iy - 30.0f * s, bodyBr);
                    SolidBrush inBr(Color(255, 11, 12, 15));
                    Pen inPen(ui::kGold, 1.2f);
                    ui::FillRound(g, ix, iy, iw, ih, 8.0f * s, inBr);
                    ui::StrokeRound(g, ix, iy, iw, ih, 8.0f * s, inPen);
                    Font inF(bf, 12.2f * s, bs, UnitPoint);
                    if (g_newNameBuf.empty()) {
                        const wchar_t* phTxt = (g_newFrom100 && show100) ? T(L"Y\u00FCzde 100 Hik\u00E2ye") : T(L"\u00D6rn: Benim Hik\u00E2yem...");
                        g.DrawString(phTxt, -1, &inF, RectF(ix + 14.0f * s, iy, iw - 28.0f * s, ih), &sfLeftMid, &dimBr);
                    }
                    bool caretOn = ((GetTickCount64() / 450) % 2) == 0;
                    std::wstring disp = g_newNameBuf + (caretOn ? L"|" : L"");
                    g.DrawString(disp.c_str(), -1, &inF, RectF(ix + 14.0f * s, iy, iw - 28.0f * s, ih), &sfLeftMid, &textBr);
                    REAL by = my + mh - 68.0f * s, bh = 42.0f * s;
                    ui::GhostBtn(g, HIT_BTN_MODAL_CANCEL, ix, by, 140.0f * s, bh, T(L"\u0130ptal"), s);
                    ui::PrimaryBtn(g, HIT_BTN_MODAL_OK, mx + mw - 236.0f * s, by, 204.0f * s, bh, T(L"Olu\u015Ftur & Ba\u015Flat"), s);
                } else {
                    ui::Text(g, T(L"Profili Sil"), modTitleF, ix, my + 28.0f * s, textBr);
                    std::wstring target = (g_selectedIdx >= 0 && g_selectedIdx < static_cast<int>(g_profiles.size())) ? g_profiles[g_selectedIdx].name : L"";
                    std::wstring msg = T(L"\"%ls\" profili kal\u0131c\u0131 olarak silinecek.");
                    size_t pos = msg.find(L"%ls");
                    if (pos != std::wstring::npos) msg.replace(pos, 3, target);
                    ui::Text(g, ui::Ellipsize(g, msg, bodyF, iw), bodyF, ix, my + 82.0f * s, bodyBr);
                    REAL by = my + mh - 68.0f * s, bh = 42.0f * s;
                    ui::GhostBtn(g, HIT_BTN_MODAL_CANCEL, ix, by, 140.0f * s, bh, T(L"Vazge\u00E7"), s);
                    ui::DangerBtn(g, HIT_BTN_MODAL_OK, mx + mw - 172.0f * s, by, 140.0f * s, bh, T(L"Sil"), s);
                }
            } else if (g_uiState == UI_PRELAUNCH_WARN) {
                dimAll();
                REAL mw = 608.0f * s, mh = 290.0f * s, mx = (sw - mw) * 0.5f, my = (sh - mh) * 0.5f;
                ui::Panel(g, mx, my, mw, mh, s);
                REAL ix = mx + 32.0f * s, iw = mw - 64.0f * s;
                ui::Text(g, T(L"D\u00FC\u015F\u00FCk Sanal Bellek Uyar\u0131s\u0131"), modTitleF, ix, my + 28.0f * s, goldBr);
                wchar_t msg[320]{};
                swprintf(msg, 320, T(L"Sistemin toplam sanal belle\u011Fi (Commit) %.1f GB. GTA VI'n\u0131n y\u00FCklenirken kapanmamas\u0131 i\u00E7in en az 36 GB \u00F6nerilir."), g_prelaunchCommitGB);
                g.DrawString(msg, -1, &bodyF, RectF(ix, my + 78.0f * s, iw, 92.0f * s), nullptr, &bodyBr);
                if (g_prelaunchFixing) {
                    ui::Text(g, T(L"Sanal bellek (pagefile) ayarlan\u0131yor, l\u00FCtfen bekle..."), bodyF, ix, my + 174.0f * s, goldBr);
                } else {
                    REAL by = my + mh - 66.0f * s, bh = 42.0f * s;
                    ui::GhostBtn(g, HIT_PRELAUNCH_SKIP, ix, by, 184.0f * s, bh, T(L"Yine de Ba\u015Flat"), s);
                    ui::PrimaryBtn(g, HIT_PRELAUNCH_FIX, mx + mw - 266.0f * s, by, 234.0f * s, bh, T(L"Otomatik D\u00FCzelt (36 GB)"), s);
                }
            } else if (g_uiState == UI_IMPORT) {
                dimAll();
                REAL mw = 608.0f * s, mh = 268.0f * s, mx = (sw - mw) * 0.5f, my = (sh - mh) * 0.5f;
                ui::Panel(g, mx, my, mw, mh, s);
                REAL lx = mx + 32.0f * s, lw = mw - 64.0f * s;
                ui::Text(g, T(L"%100 Hik\u00E2ye Paketi"), modTitleF, lx, my + 28.0f * s, textBr);
                bool has100 = Has100();
                int idx100 = Find100ProfileIdx();
                Font rowT(df, 12.0f * s, ds, UnitPoint);
                Font rowS(bf, std::max(9.6f, 10.0f * s), bs, UnitPoint);
                REAL ry = my + 78.0f * s, rowH = 86.0f * s;
                ui::GlassCard(g, lx, ry, lw, rowH, 9.0f * s);
                ui::Text(g, T(L"Y\u00FCzde 100 Hik\u00E2ye"), rowT, lx + 18.0f * s, ry + 18.0f * s, textBr);
                std::wstring stLine = (idx100 >= 0) ? (T(L"\u2714 Y\u00FCkl\u00FC: ") + g_profiles[idx100].name)
                                    : (has100 ? T(L"Haz\u0131r paket mevcut  \u2022  Tek t\u0131kla eklenir")
                                              : T(L"Haz\u0131r %100 paketi bulunamad\u0131"));
                ui::Text(g, ui::Ellipsize(g, stLine, rowS, lw - 200.0f * s), rowS, lx + 18.0f * s, ry + 48.0f * s, subBr);
                REAL bw = 152.0f * s, bh = 40.0f * s, bx = lx + lw - bw - 16.0f * s, bby = ry + (rowH - bh) * 0.5f;
                if (idx100 >= 0 && g_profiles.size() > 1) ui::DangerBtn(g, HIT_IMP_PICK, bx, bby, bw, bh, T(L"Kald\u0131r"), s);
                else if (idx100 < 0 && has100) ui::PrimaryBtn(g, HIT_IMP_ALL, bx, bby, bw, bh, T(L"Y\u00FCkle"), s);
                ui::GhostBtn(g, HIT_IMP_CLOSE, lx + lw - 140.0f * s, my + mh - 64.0f * s, 140.0f * s, 40.0f * s, T(L"Kapat"), s);
            }

            // ================= OVERLAY POPOVERS (PLAY MENU, UPDATE POPOVER, LANG) =================
            // 1. Split Play Dropdown Menu (smooth symmetric open/close alpha)
            if (g_animUi.playMenuAnim > 0.01f && g_uiState == UI_SELECT && g_navPage == NAV_HOME) {
                float pa = kzfx::SmoothStep(0.0f, 1.0f, g_animUi.playMenuAnim);
                int a255 = static_cast<int>(std::round(255.0f * pa));
                REAL mW = 326.0f * s, rH = 60.0f * s, mH = rH * 3.0f + 16.0f * s;
                REAL mX = playBtnX;
                REAL mY = playBtnY - mH - 10.0f * s + (1.0f - pa) * 10.0f * s;
                ui::Panel(g, mX, mY, mW, mH, s, pa);
                struct PMRow { int id; int icon; const wchar_t* title; const wchar_t* sub; };
                const PMRow pm[3] = {
                    {HIT_PLAY_NOW, 0, L"\u015Eimdi Oyna", L"Do\u011Frudan oyunu ba\u015Flat"},
                    {HIT_PLAY_PREP_RUN, 1, L"Haz\u0131rla ve Oyna", L"Shader'lar\u0131 derle, tak\u0131lmas\u0131z ba\u015Fla"},
                    {HIT_PLAY_PREP_ONLY, 2, L"Yaln\u0131zca Shader'lar\u0131 Haz\u0131rla", L"Oyuna girmeden \u00F6nbelle\u011Fi doldur"}
                };
                Font ptF(df, 11.2f * s, ds, UnitPoint);
                Font psF(bf, 9.6f * s, bs, UnitPoint);
                SolidBrush pmTextBr(ui::A(ui::kText, a255));
                SolidBrush pmSubBr(ui::A(ui::kSub, a255));
                SolidBrush pmDivBr(Color(static_cast<BYTE>(a255), 34, 40, 54));
                for (int i = 0; i < 3; ++i) {
                    REAL ry = mY + 8.0f * s + i * rH;
                    float hv = g_animUi.GetHover(pm[i].id);
                    if (hv > 0.02f) {
                        SolidBrush hBg(Color(static_cast<BYTE>(210.0f * hv * pa), 34, 40, 54));
                        ui::FillRound(g, mX + 8.0f * s, ry + 2.0f * s, mW - 16.0f * s, rH - 4.0f * s, 8.0f * s, hBg);
                    }
                    if (i > 0) {
                        g.FillRectangle(&pmDivBr, mX + 16.0f * s, ry, mW - 32.0f * s, 1.0f);
                    }
                    REAL icX = mX + 28.0f * s, icY = ry + rH * 0.5f;
                    Pen icPen(ui::A(pm[i].icon == 0 ? ui::Theme().bright : ui::kSub, a255), 1.65f * s);
                    icPen.SetLineCap(LineCapRound, LineCapRound, DashCapFlat);
                    icPen.SetLineJoin(LineJoinRound);
                    if (pm[i].icon == 0) {
                        SolidBrush pb(ui::A(ui::Theme().bright, a255));
                        ui::PlayIcon(g, icX, icY, 7.6f * s, pb);
                    } else {
                        ui::CubeIcon(g, icX, icY, 8.5f * s, icPen);
                    }
                    ui::Text(g, T(pm[i].title), ptF, mX + 48.0f * s, ry + 11.0f * s, pmTextBr);
                    ui::Text(g, T(pm[i].sub), psF, mX + 48.0f * s, ry + 32.0f * s, pmSubBr);
                    if (g_playMenuOpen) g_hitZones.push_back({pm[i].id, RectF(mX + 8.0f * s, ry, mW - 16.0f * s, rH)});
                }
            }

            // 2. Top-Right Update Popover (anchored under Download icon, symmetric alpha)
            if (g_animUi.updPopAnim > 0.01f) {
                float ua = kzfx::SmoothStep(0.0f, 1.0f, g_animUi.updPopAnim);
                int uA255 = static_cast<int>(std::round(255.0f * ua));
                REAL uW = 316.0f * s, uH = 212.0f * s;
                REAL uX = std::min(sw - uW - 16.0f * s, std::max(16.0f * s, updBtnX - uW * 0.65f));
                REAL uY = topBarH + 8.0f * s - (1.0f - ua) * 10.0f * s;
                ui::Panel(g, uX, uY, uW, uH, s, ua);
                if (g_updPopOpen) g_hitZones.push_back({HIT_UPD_POP_BG, RectF(uX, uY, uW, uH)});
                REAL up = 18.0f * s, iy = uY + up;
                {
                    Font ebF(df, std::max(8.8f, 9.2f * s), ds, UnitPoint);
                    SolidBrush ebBr(Color(static_cast<BYTE>(uA255), 148, 158, 178));
                    ui::Text(g, T(L"G\u00DCNCELLEME MERKEZ\u0130"), ebF, uX + up, iy, ebBr);
                }
                iy += 22.0f * s;
                Font uTitleF(df, 12.2f * s, ds, UnitPoint);
                Font uBodyF(bf, 9.8f * s, bs, UnitPoint);
                SolidBrush uTextBr(ui::A(ui::kText, uA255));
                SolidBrush uSubBr(ui::A(ui::kSub, uA255));
                SolidBrush uGoldBr(ui::A(ui::kGold, uA255));
                SolidBrush uGreenBr(ui::A(ui::kGreen, uA255));
                SolidBrush uRedBr(ui::A(ui::kRed, uA255));
                std::wstring instLine = L"Kozmos v" + kzpk::InstalledVersion(g_baseDir, KOZMOS_VERSION) + L"  \u2022  VODKA " + (kz::S.updInstalled.empty() ? std::wstring(L"0.8.1-kozmos4") : kz::S.updInstalled);
                ui::Text(g, instLine, uBodyF, uX + up, iy, uSubBr);
                iy += 26.0f * s;
                SolidBrush dv(Color(static_cast<BYTE>(uA255), 38, 44, 58));
                g.FillRectangle(&dv, uX + up, iy, uW - up * 2.0f, 1.0f);
                iy += 14.0f * s;

                bool updReady = (!kz::S.ghBusy && kz::S.ghRel.ok && kz::S.ghRel.updateAvailable && !kz::S.ghRel.zipUrl.empty());
                if (kz::S.ghBusy) {
                    ui::Text(g, kz::S.ghBusyText.empty() ? T(L"Denetleniyor...") : kz::S.ghBusyText, uTitleF, uX + up, iy, uGoldBr);
                    iy += 28.0f * s;
                    REAL bw = uW - up * 2.0f;
                    SolidBrush trk(Color(static_cast<BYTE>(uA255), 30, 35, 46));
                    ui::FillRound(g, uX + up, iy, bw, 7.0f * s, 3.5f * s, trk);
                    REAL fw = kz::S.ghPct > 0 ? std::max(10.0f * s, bw * (std::min(100, kz::S.ghPct) / 100.0f)) : bw * 0.35f;
                    SolidBrush fb(ui::A(ui::Theme().bright, uA255));
                    ui::FillRound(g, uX + up, iy, fw, 7.0f * s, 3.5f * s, fb);
                } else if (kz::S.pkgRestart) {
                    g.FillEllipse(&uGreenBr, uX + up, iy + 6.0f * s, 8.0f * s, 8.0f * s);
                    ui::Text(g, T(L"G\u00FCncelleme kuruldu"), uTitleF, uX + up + 16.0f * s, iy, uTextBr);
                    if (g_updPopOpen) ui::PrimaryBtn(g, HIT_UPD_POP_RESTART, uX + up, uY + uH - 96.0f * s, uW - up * 2.0f, 38.0f * s, T(L"Yeniden Ba\u015Flat"), s);
                } else if (updReady) {
                    g.FillEllipse(&uGoldBr, uX + up, iy + 6.0f * s, 8.0f * s, 8.0f * s);
                    std::wstring nTxt = T(L"Yeni s\u00FCr\u00FCm haz\u0131r: v") + kz::W(kz::S.ghRel.version);
                    ui::Text(g, nTxt, uTitleF, uX + up + 16.0f * s, iy, uTextBr);
                    if (g_updPopOpen) ui::PrimaryBtn(g, HIT_UPD_POP_APPLY, uX + up, uY + uH - 96.0f * s, uW - up * 2.0f, 38.0f * s, T(L"\u015Eimdi G\u00FCncelle"), s);
                } else if (kz::S.ghRel.ok) {
                    g.FillEllipse(&uGreenBr, uX + up, iy + 6.0f * s, 8.0f * s, 8.0f * s);
                    ui::Text(g, T(L"Launcher g\u00FCncel"), uTitleF, uX + up + 16.0f * s, iy, uTextBr);
                    ui::Text(g, T(L"En son s\u00FCr\u00FCm\u00FC kullan\u0131yorsun."), uBodyF, uX + up, iy + 26.0f * s, uSubBr);
                } else if (kz::S.ghChecked && !kz::S.ghRel.error.empty()) {
                    ui::Text(g, T(L"Kontrol edilemedi"), uTitleF, uX + up, iy, uRedBr);
                    ui::Text(g, T(L"Ba\u011Flant\u0131n\u0131 kontrol edip tekrar dene."), uBodyF, uX + up, iy + 26.0f * s, uSubBr);
                } else {
                    ui::Text(g, T(L"S\u00FCr\u00FCm kontrol\u00FC haz\u0131r"), uTitleF, uX + up, iy, uTextBr);
                }

                REAL footY = uY + uH - 46.0f * s;
                if (g_updPopOpen) {
                    ui::GhostBtn(g, HIT_UPD_POP_CHECK, uX + up, footY, 108.0f * s, 32.0f * s, T(L"Denetle"), s);
                    Font lkF(df, 9.6f * s, ds, UnitPoint);
                    std::wstring lkTxt = T(L"G\u00FCncelleme Ayarlar\u0131");
                    REAL lkw = ui::TextW(g, lkTxt, lkF) + 12.0f * s;
                    g.DrawString(lkTxt.c_str(), -1, &lkF, RectF(uX + uW - up - lkw, footY, lkw, 32.0f * s), &sfRightMid, &uGoldBr);
                    g_hitZones.push_back({HIT_UPD_POP_SETTINGS, RectF(uX + uW - up - lkw, footY, lkw, 32.0f * s)});
                }
            }

            // 3. Language Popover anchored below top-right lang pill
            if (g_langOpen) {
                REAL rowH = 36.0f * s, lw = 212.0f * s;
                REAL lx = sw - lw - 16.0f * s, lh = rowH * kzl::L__COUNT + 42.0f * s;
                REAL ly = topBarH + 8.0f * s;
                ui::Panel(g, lx, ly, lw, lh, s);
                g_hitZones.push_back({HIT_LANG_BASE + 99, RectF(lx, ly, lw, lh)});
                Font capF(df, std::max(8.6f, 9.0f * s), ds, UnitPoint);
                ui::Text(g, ui::Upper(T(L"D\u0130L")) + L" / LANGUAGE", capF, lx + 14.0f * s, ly + 12.0f * s, dimBr);
                FontFamily zf(L"Microsoft YaHei UI");
                Font rowF(bf, 10.2f * s, bs, UnitPoint);
                Font rowBold(df, 10.2f * s, ds, UnitPoint);
                Font zF(&zf, 10.2f * s, FontStyleRegular, UnitPoint);
                for (int i = 0; i < kzl::L__COUNT; ++i) {
                    REAL ryy = ly + 34.0f * s + rowH * i;
                    bool cur = (i == kzl::g_lang), hov = (g_hoverId == HIT_LANG_BASE + i);
                    if (cur) {
                        SolidBrush rb(Color(255, 34, 40, 52));
                        ui::FillRound(g, lx + 6.0f * s, ryy + 2.0f * s, lw - 12.0f * s, rowH - 4.0f * s, 7.0f * s, rb);
                    } else if (hov) {
                        SolidBrush rb(Color(255, 28, 32, 42));
                        ui::FillRound(g, lx + 6.0f * s, ryy + 2.0f * s, lw - 12.0f * s, rowH - 4.0f * s, 7.0f * s, rb);
                    }
                    g_hitZones.push_back({HIT_LANG_BASE + i, RectF(lx + 6.0f * s, ryy, lw - 12.0f * s, rowH)});
                    const Font& nf = (i == kzl::L_ZH) ? zF : (cur ? rowBold : rowF);
                    g.DrawString(kzl::kNames[i], -1, &nf, RectF(lx + 14.0f * s, ryy, lw - 46.0f * s, rowH), &sfLeftMid, cur ? &textBr : &subBr);
                    if (cur) {
                        Pen ck(ui::kGold, 1.9f * s);
                        ui::CheckIcon(g, lx + lw - 22.0f * s, ryy + rowH * 0.5f, 4.8f * s, ck);
                    }
                }
            }

            ui::Toast(g, sw, s);
        }
        if (g_introActive) {
            float it = static_cast<float>(GetTickCount64() - g_introStartTick) / static_cast<float>(kIntroMs);
            if (it >= 1.0f) {
                g_introActive = false;
            } else {
                g_hitZones.clear();
                kzfx::DrawIntroSplash(g, g_introImg, sw, sh, s, it, T(L"Atlamak i\u00E7in t\u0131kla"));
            }
        }
    }

    BitBlt(hdcWin, 0, 0, g_scrW, g_scrH, g_backDc, 0, 0, SRCCOPY);
}
