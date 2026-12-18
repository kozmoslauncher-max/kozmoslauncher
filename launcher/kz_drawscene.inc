static void DrawScene(HWND hwnd, HDC hdcWin) {
    g_hitZones.clear();

    HDC srcBg = (g_uiState == UI_LOADING) ? g_bgLoadDc : g_bgMenuDc;
    BitBlt(g_backDc, 0, 0, g_scrW, g_scrH, srcBg, 0, 0, SRCCOPY);

    {
        Graphics g(g_backDc);
        g.SetSmoothingMode(SmoothingModeAntiAlias);
        g.SetTextRenderingHint(TextRenderingHintClearTypeGridFit);
        g.SetInterpolationMode(InterpolationModeHighQualityBicubic);

        REAL sw = static_cast<REAL>(g_scrW), sh = static_cast<REAL>(g_scrH), s = g_scale;
        FontFamily ff(kzl::UiFont()), hf(ui::HeavyFamily()), sf(ui::SemiFamily());
        SolidBrush whiteBr(Color(255, 255, 255, 255));
        SolidBrush mutedBr(Color(160, 255, 255, 255));
        SolidBrush pinkBr(ui::kPink);
        StringFormat sfCenter;
        sfCenter.SetAlignment(StringAlignmentCenter);
        sfCenter.SetLineAlignment(StringAlignmentCenter);
        StringFormat sfLeftMid;
        sfLeftMid.SetLineAlignment(StringAlignmentCenter);
        sfLeftMid.SetFormatFlags(StringFormatFlagsNoWrap);
        sfLeftMid.SetTrimming(StringTrimmingEllipsisCharacter);

        if (g_uiState == UI_LOADING) {
            // sol alt: yuklenen hikaye
            REAL x = 96.0f * s, y = sh - 176.0f * s;
            ui::Eyebrow(g, T(L"H\x0130K\x00C2YE Y\x00DCKLEN\x0130YOR"), x, y, s, false);
            if (g_selectedIdx >= 0 && g_selectedIdx < static_cast<int>(g_profiles.size())) {
                Font big(&hf, 40.0f * s, FontStyleRegular, UnitPoint);
                std::wstring nm = ui::Ellipsize(g, g_profiles[g_selectedIdx].name, big, sw * 0.62f);
                SolidBrush shBr(Color(120, 0, 0, 0));
                ui::Text(g, nm, big, x + 2.0f * s, y + 32.0f * s, shBr);
                ui::Text(g, nm, big, x, y + 30.0f * s, whiteBr);
            }
            // sag alt: donen halka + durum
            REAL r = 21.0f * s, cx = sw - 112.0f * s, cy = sh - 106.0f * s;
            Pen trackPen(Color(38, 255, 255, 255), 4.0f * s);
            g.DrawEllipse(&trackPen, cx - r, cy - r, 2 * r, 2 * r);
            LinearGradientBrush arcBr(PointF(cx - r - 1.0f, 0), PointF(cx + r + 1.0f, 0), ui::kPink, ui::kOrange);
            Pen arcPen(&arcBr, 4.0f * s);
            arcPen.SetStartCap(LineCapRound);
            arcPen.SetEndCap(LineCapRound);
            g.DrawArc(&arcPen, cx - r, cy - r, 2 * r, 2 * r, g_animPhase * 360.0f, 250.0f);
            Font lf(&sf, 10.5f * s, FontStyleRegular, UnitPoint);
            std::wstring lt = ui::Upper(T(g_loadText.c_str()));
            REAL tw = ui::TrackW(g, lt, lf, 1.8f * s);
            ui::Track(g, lt, lf, cx - r - 24.0f * s - tw, cy - lf.GetHeight(&g) / 2, whiteBr, 1.8f * s);
        } else if (g_uiState == UI_SETTINGS) {
            DrawSettings(g, sw, sh, s);
            ui::Toast(g, sw, s);
        } else {
            // ---------------- ust cubuk: dil, ayarlar, cikis (yazi dugmeleri)
            Font navF(&hf, 10.0f * s, FontStyleRegular, UnitPoint);
            REAL navMid = 32.0f * s, navH = navF.GetHeight(&g), navTr = 1.5f * s;
            REAL nx = sw - 22.0f * s;
            {
                REAL cw = 32.0f * s, ch = 28.0f * s, cyW = navMid - ch * 0.5f;
                REAL xClose = nx - cw, xMin = xClose - 6.0f * s - cw;
                ui::WinCtrlBtn(g, HIT_WIN_MIN, xMin, cyW, cw, ch, 0, s, false);
                ui::WinCtrlBtn(g, HIT_WIN_CLOSE, xClose, cyW, cw, ch, 3, s, true);
                SolidBrush div(Color(44, 255, 255, 255));
                g.FillRectangle(&div, xMin - 18.0f * s, navMid - 11.0f * s, 1.0f, 22.0f * s);
                nx = xMin - 36.0f * s;
            }
            auto underline = [&](REAL x0, REAL w) {
                std::unique_ptr<LinearGradientBrush> ub(ui::Vice(x0, x0 + w));
                g.FillRectangle(ub.get(), x0, navMid + navH / 2 + 6.0f * s, w, 2.5f * s);
            };
            {   // AYARLAR
                std::wstring t = T(L"AYARLAR");
                REAL tw = ui::TrackW(g, t, navF, navTr), x0 = nx - tw;
                bool hv = g_hoverId == HIT_BTN_SETTINGS;
                SolidBrush tb(hv ? Color(255, 255, 255, 255) : Color(215, 255, 255, 255));
                ui::Track(g, t, navF, x0, navMid - navH / 2, tb, navTr);
                bool hasGhUpd = kz::S.ghRel.ok && kz::S.ghRel.updateAvailable && !kz::S.ghRel.zipUrl.empty();
                if (kz::S.updAvailable || hasGhUpd || kz::S.pkgRestart) g.FillEllipse(&pinkBr, nx + 4.0f * s, navMid - navH / 2 - 4.0f * s, 8.5f * s, 8.5f * s);
                if (hv) underline(x0, tw);
                g_hitZones.push_back({HIT_BTN_SETTINGS, RectF(x0 - 10.0f * s, navMid - 22.0f * s, tw + 20.0f * s, 44.0f * s)});
                nx = x0 - 38.0f * s;
            }
            REAL langR = nx, langL;  // dil listesi bunun altina acilir
            {   // DIL
                std::wstring t = ui::Upper(kzl::kNames[kzl::g_lang]);
                FontFamily lfam(kzl::g_lang == kzl::L_ZH ? L"Microsoft YaHei UI" : L"Segoe UI Black");
                Font lF(&lfam, 9.6f * s, FontStyleRegular, UnitPoint);
                REAL tw = ui::TrackW(g, t, lF, navTr);
                REAL iconW = 18.0f * s, chevW = 11.0f * s;
                REAL x0 = nx - chevW - 9.0f * s - tw - 9.0f * s - iconW;
                bool hv = g_hoverId == HIT_BTN_LANG || g_langOpen;
                Color tc = hv ? Color(255, 255, 255, 255) : Color(215, 255, 255, 255);
                SolidBrush tb(tc);
                Pen ip(tc, 1.5f * s);
                ui::GlobeIcon(g, x0 + iconW / 2, navMid, 8.0f * s, ip);
                ui::Track(g, t, lF, x0 + iconW + 9.0f * s, navMid - lF.GetHeight(&g) / 2, tb, navTr);
                ui::Chevron(g, nx - chevW / 2, navMid, 4.2f * s, ip, 0);
                if (hv) underline(x0 + iconW + 9.0f * s, tw);
                g_hitZones.push_back({HIT_BTN_LANG, RectF(x0 - 10.0f * s, navMid - 22.0f * s, nx - x0 + 20.0f * s, 44.0f * s)});
                langL = x0;
            }
            REAL supL = langL;
            {   // DESTEK (Discord ile Dil arasinda)
                std::wstring t = T(L"DESTEK");
                REAL tw = ui::TrackW(g, t, navF, navTr), x0 = langL - 32.0f * s - tw;
                bool hv = g_hoverId == HIT_BTN_SUPPORT;
                SolidBrush tb(hv ? Color(255, 255, 255, 255) : Color(235, 0, 245, 212));
                ui::Track(g, t, navF, x0, navMid - navH / 2, tb, navTr);
                if (hv) underline(x0, tw);
                g_hitZones.push_back({HIT_BTN_SUPPORT, RectF(x0 - 10.0f * s, navMid - 22.0f * s, tw + 20.0f * s, 44.0f * s)});
                supL = x0;
            }
            {   // DISCORD kose dugmesi + yaninda canli surum/guncelleme rozeti
                REAL dw = 124.0f * s, dh = 32.0f * s;
                REAL dx = supL - 26.0f * s - dw;
                ui::DiscordBtn(g, HIT_BTN_DISCORD, dx, navMid - dh * 0.5f, dw, dh, L"DISCORD", s);

                bool hasGhUpd = kz::S.ghRel.ok && kz::S.ghRel.updateAvailable && !kz::S.ghRel.zipUrl.empty();
                std::wstring uLbl;
                Color dotCol(255, 76, 224, 152);
                if (kz::S.pkgRestart) {
                    uLbl = T(L"G\x00DCNCELLEND\x0130  \x2022  YEN\x0130" L"DEN BA\x015ELAT");
                    dotCol = ui::kCyan;
                } else if (kz::S.ghInstalling) {
                    uLbl = T(L"G\x00DCNCELLEN\x0130YOR %") + std::to_wstring(kz::S.ghPct);
                    dotCol = ui::kCyan;
                } else if (kz::S.ghBusy) {
                    uLbl = T(L"G\x00DCNCELLEME KONTROL...");
                    dotCol = ui::kCyan;
                } else if (hasGhUpd) {
                    uLbl = T(L"YEN\x0130 S\x00DCR\x00DCM v") + kz::W(kz::S.ghRel.version) + T(L"  \x2022  G\x00DCNCELLE");
                    dotCol = ui::kPink;
                } else {
                    std::wstring curV = kzpk::InstalledVersion(g_baseDir, KOZMOS_VERSION);
                    uLbl = L"v" + curV + (kz::S.ghRel.ok ? T(L"  \x2022  G\x00DCNCEL") : T(L"  \x2022  G\x00DCNCELLEME"));
                }
                Font uF(&hf, 8.8f * s, FontStyleRegular, UnitPoint);
                REAL uTr = 1.2f * s, uTw = ui::TrackW(g, uLbl, uF, uTr);
                REAL uh = 32.0f * s, uw = uTw + 40.0f * s;
                REAL ux = dx - 16.0f * s - uw;
                float uhv = g_animUi.GetHover(HIT_BTN_UPDATE);
                bool uprs = (g_pressedId == HIT_BTN_UPDATE);
                REAL uy = (navMid - uh * 0.5f) + (uprs ? 1.5f * s : (-1.5f * uhv * s));
                REAL urad = uh * 0.5f;

                if (hasGhUpd || kz::S.pkgRestart || kz::S.ghInstalling) {
                    Color g0 = hasGhUpd ? Color(static_cast<BYTE>(60 + 50 * uhv), 255, 42, 146) : Color(static_cast<BYTE>(55 + 45 * uhv), 0, 245, 212);
                    SolidBrush glb(g0);
                    ui::FillRound(g, ux - 3.0f * s, uy - 2.0f * s, uw + 6.0f * s, uh + 4.0f * s, urad + 2.0f * s, glb);
                }
                SolidBrush uBg(Color(static_cast<BYTE>((hasGhUpd || kz::S.pkgRestart || kz::S.ghInstalling) ? 232 : (175 + 45 * uhv)), 18, 12, 34));
                ui::FillRound(g, ux, uy, uw, uh, urad, uBg);
                if (kz::S.ghInstalling && kz::S.ghPct > 0) {
                    GraphicsState uClip = g.Save();
                    REAL fillW = uw * (static_cast<REAL>(std::max(2, std::min(100, kz::S.ghPct))) / 100.0f);
                    g.SetClip(RectF(ux, uy, fillW, uh));
                    LinearGradientBrush pBr(PointF(ux, uy), PointF(ux + uw, uy + uh),
                                            Color(150, 255, 60, 172), Color(150, 0, 245, 212));
                    ui::FillRound(g, ux, uy, uw, uh, urad, pBr);
                    g.Restore(uClip);
                }
                if (hasGhUpd) {
                    LinearGradientBrush rBr(PointF(ux, uy), PointF(ux + uw, uy + uh), ui::kPink, ui::kCyan);
                    Pen rPen(&rBr, (1.5f + 0.5f * uhv) * s);
                    ui::StrokeRound(g, ux, uy, uw, uh, urad, rPen);
                } else {
                    Pen rPen(kz::S.pkgRestart ? Color(235, 0, 245, 212) : Color(static_cast<BYTE>(70 + 115 * uhv), 255, 255, 255), (1.1f + 0.4f * uhv) * s);
                    ui::StrokeRound(g, ux, uy, uw, uh, urad, rPen);
                }
                REAL dsz = 8.0f * s;
                SolidBrush dBr(dotCol);
                g.FillEllipse(&dBr, ux + 13.0f * s, uy + (uh - dsz) * 0.5f, dsz, dsz);
                SolidBrush uTb(Color(255, 255, 255, 255));
                ui::Track(g, uLbl, uF, ux + 27.0f * s, uy + (uh - uF.GetHeight(&g)) * 0.5f, uTb, uTr);
                g_hitZones.push_back({HIT_BTN_UPDATE, RectF(ux, navMid - uh * 0.5f, uw, uh)});
            }

            // ---------------- sag ust: canli donanim profili + VRAM butcesi ozeti (tiklanabilir)
            {
                kzsf::Safe sfP = kzsf::Profile(kz::S.hw);
                kz::Row* prP = kz::FindRow(kz::R_PRESET);
                int tP = (prP && prP->sel >= 0 && prP->sel < 4) ? prP->sel : (kz::S.hw.bottleneckClass == 0 ? 0 : 2);
                int estMB = kzsc::EstimateVramMB(tP, kz::SelVal(kz::R_RES), kz::SelVal(kz::R_TEXDETAIL), kz::SelVal(kz::R_FG), sfP.rtLow);
                unsigned long long totMB = kz::S.hw.vramMB > 0 ? kz::S.hw.vramMB : 8192ull;
                std::string smVal = kz::SelVal(kz::R_SIMPLE_MODE);
                const wchar_t* smLbl = (smVal == "akicilik") ? L"AKICILIK" : (smVal == "kalite") ? L"KAL\x0130TE" : L"OTOMAT\x0130K";
                wchar_t chipTxt[128] = {};
                swprintf(chipTxt, 128, L"%ls  \x2022  VRAM ~%.1f / %.1f GB", smLbl, estMB / 1024.0, totMB / 1024.0);
                Font chF(&sf, std::max(8.8f, 9.0f * s), FontStyleBold, UnitPoint);
                REAL cwC = std::max(248.0f * s, ui::TextW(g, chipTxt, chF) + 34.0f * s), chC = 34.0f * s;
                REAL cxC = sw - 56.0f * s - cwC, cyC = 76.0f * s;
                float chv = g_animUi.GetHover(HIT_BTN_PROFILE_MODE);
                SolidBrush chBg(Color(static_cast<BYTE>(175 + 45 * chv), 18, 12, 34));
                double rat = std::min(1.15, (double)estMB / (double)totMB);
                Color chCol = (rat > 0.92) ? Color(255, 255, 92, 118) : (rat > 0.78) ? Color(255, 255, 200, 86) : ui::kCyan;
                Pen chBd(Color(static_cast<BYTE>(75 + 110 * chv), chCol.GetR(), chCol.GetG(), chCol.GetB()), 1.0f * s);
                ui::FillRound(g, cxC, cyC, cwC, chC, 17.0f * s, chBg);
                ui::StrokeRound(g, cxC, cyC, cwC, chC, 17.0f * s, chBd);
                SolidBrush dotC(chCol);
                g.FillEllipse(&dotC, cxC + 12.0f * s, cyC + (chC - 7.0f * s) * 0.5f, 7.0f * s, 7.0f * s);
                g.DrawString(chipTxt, -1, &chF, RectF(cxC + 25.0f * s, cyC, cwC - 32.0f * s, chC), &sfLeftMid, &whiteBr);
                g_hitZones.push_back({HIT_BTN_PROFILE_MODE, RectF(cxC, cyC, cwC, chC)});
            }

            // ---------------- sol: secili hikaye
            int total = static_cast<int>(g_profiles.size());
            bool haveSel = g_selectedIdx >= 0 && g_selectedIdx < total;
            REAL hx = 56.0f * s, hy = std::min(190.0f * s, sh - 500.0f * s);
            if (hy < 92.0f * s) hy = 92.0f * s;
            {
                const ProfileInfo* p = haveSel ? &g_profiles[g_selectedIdx] : nullptr;
                ui::Eyebrow(g, (p && p->isActive) ? T(L"SON OYNANAN") : T(L"H\x0130K\x00C2YE PROF\x0130L\x0130"), hx, hy, s);
                Font titleF(&hf, 42.0f * s, FontStyleRegular, UnitPoint);
                std::wstring title = p ? p->name : std::wstring(T(L"YEN\x0130 H\x0130K\x00C2YE"));
                title = ui::Ellipsize(g, title, titleF, std::min(900.0f * s, sw * 0.58f));
                SolidBrush shBr(Color(145, 0, 0, 0));
                ui::Text(g, title, titleF, hx + 3.0f * s, hy + 24.0f * s, shBr);
                ui::Text(g, title, titleF, hx - 1.5f * s, hy + 21.0f * s, whiteBr);
                Font metaF(&sf, std::max(10.8f, 12.2f * s), FontStyleRegular, UnitPoint);
                SolidBrush metaBr(Color(232, 240, 238, 252));
                std::wstring meta = p ? p->subText : std::wstring(T(L"Yeni Hik\x00E2ye (1. G\x00F6revden Ba\x015Flar)"));
                ui::Text(g, meta, metaF, hx, hy + 94.0f * s, metaBr);

                REAL by = hy + 136.0f * s, bh = 54.0f * s, bx = hx;
                Font gbF(&hf, 10.6f * s, FontStyleRegular, UnitPoint);
                auto fitW = [&](const std::wstring& t, REAL minW) { return std::max(minW, ui::TrackW(g, t, gbF, 1.5f * s) + 48.0f * s); };
                if (p) {
                    std::wstring pl = p->isEmpty ? T(L"BA\x015ELAT") : T(L"DEVAM ET");
                    Font pbF(&hf, 12.2f * s, FontStyleRegular, UnitPoint);
                    REAL pw = std::max(250.0f * s, ui::TrackW(g, pl, pbF, 2.0f * s) + 78.0f * s);
                    ui::PrimaryBtn(g, HIT_BTN_CONT, bx, by, pw, bh, pl, s, true);
                    bx += pw + 14.0f * s;
                    std::wstring nl = T(L"YEN\x0130 H\x0130K\x00C2YE");
                    REAL nw = fitW(nl, 186.0f * s);
                    ui::GhostBtn(g, HIT_BTN_NEW, bx, by, nw, bh, nl, s);
                    bx += nw + 10.0f * s;
                } else {
                    std::wstring nl = T(L"YEN\x0130 H\x0130K\x00C2YE");
                    Font pbF(&hf, 12.2f * s, FontStyleRegular, UnitPoint);
                    REAL pw = std::max(250.0f * s, ui::TrackW(g, nl, pbF, 2.0f * s) + 78.0f * s);
                    ui::PrimaryBtn(g, HIT_BTN_NEW, bx, by, pw, bh, nl, s, true);
                    bx += pw + 14.0f * s;
                }
                if (p && total > 1) {
                    std::wstring dl = T(L"S\x0130L");
                    ui::GhostBtn(g, HIT_BTN_DEL, bx, by, fitW(dl, 102.0f * s), bh, dl, s, true);
                }

                REAL ky = by + bh + 30.0f * s, kx = hx;
                Font kF(&sf, std::max(9.4f, 9.8f * s), FontStyleRegular, UnitPoint);
                SolidBrush kb(Color(204, 230, 228, 246));
                struct Hint { const wchar_t* key; const wchar_t* label; };
                const Hint hints[4] = {{L"ENTER", L"Devam et"}, {L"\x2190 \x2191 \x2192 \x2193", L"Profil se\x00E7"}, {L"DEL", L"Sil"}, {L"ESC", L"\x00C7\x0131k\x0131\x015F"}};
                for (const Hint& h : hints) {
                    kx += ui::Keycap(g, h.key, kx, ky, s) + 9.0f * s;
                    std::wstring lt = T(h.label);
                    ui::Text(g, lt, kF, kx, ky - kF.GetHeight(&g) / 2, kb);
                    kx += ui::TextW(g, lt, kF) + 24.0f * s;
                }
            }

            // ---------------- alt: kayitli profiller seridi
            {
                REAL ly = sh - 224.0f * s;
                Font capF(&hf, 9.2f * s, FontStyleRegular, UnitPoint);
                SolidBrush capBr(Color(175, 255, 255, 255));
                std::wstring cap = T(L"KAYITLI PROF\x0130LLER");
                REAL capH = capF.GetHeight(&g);
                ui::Track(g, cap, capF, 56.0f * s, ly - capH / 2, capBr, 3.2f * s);
                REAL lx = 56.0f * s + ui::TrackW(g, cap, capF, 3.2f * s) + 12.0f * s;
                Font cntF(&hf, 8.6f * s, FontStyleRegular, UnitPoint);
                std::wstring cnt = std::to_wstring(total);
                REAL cw = ui::TextW(g, cnt, cntF) + 16.0f * s;
                SolidBrush pillBg(Color(38, 255, 255, 255));
                ui::FillRound(g, lx, ly - 10.0f * s, cw, 20.0f * s, 10.0f * s, pillBg);
                g.DrawString(cnt.c_str(), -1, &cntF, RectF(lx, ly - 10.0f * s, cw, 20.0f * s), &sfCenter, &whiteBr);
                lx += cw + 14.0f * s;
                {
                    std::wstring dirLbl = T(L"KAYIT KLAS\x00D6R\x00DCN\x00DC A\x00C7");
                    Font dirF(&sf, std::max(8.8f, 9.0f * s), FontStyleBold, UnitPoint);
                    REAL dirH = 26.0f * s, dirW = 30.0f * s + ui::TextW(g, dirLbl, dirF) + 14.0f * s, dirY = ly - dirH * 0.5f;
                    float hvDir = g_animUi.GetHover(HIT_BTN_SAVES_DIR);
                    SolidBrush dirBg(Color(static_cast<BYTE>(34 + 34 * hvDir), 255, 255, 255));
                    Pen dirBd(Color(static_cast<BYTE>(58 + 95 * hvDir), 255, 255, 255), 1.0f * s);
                    ui::FillRound(g, lx, dirY, dirW, dirH, 13.0f * s, dirBg);
                    ui::StrokeRound(g, lx, dirY, dirW, dirH, 13.0f * s, dirBd);
                    REAL fx = lx + 11.0f * s, fy = dirY + 7.5f * s;
                    SolidBrush icoBr(Color(235, 110, 235, 225));
                    ui::FillRound(g, fx, fy, 5.5f * s, 2.5f * s, 1.0f * s, icoBr);
                    ui::FillRound(g, fx, fy + 2.0f * s, 12.0f * s, 8.5f * s, 1.8f * s, icoBr);
                    g.DrawString(dirLbl.c_str(), -1, &dirF, RectF(lx + 27.0f * s, dirY, dirW - 29.0f * s, dirH), &sfLeftMid, &whiteBr);
                    g_hitZones.push_back({HIT_BTN_SAVES_DIR, RectF(lx, dirY, dirW, dirH)});
                    lx += dirW + 16.0f * s;
                }

                REAL cardW = 286.0f * s, cardH = 126.0f * s, gap = 16.0f * s;
                g_cardsVis = std::max(1, static_cast<int>((sw - 112.0f * s + gap) / (cardW + gap)));
                g_scrollOffset = std::max(0, std::min(g_scrollOffset, std::max(0, total - g_cardsVis)));
                bool paging = total > g_cardsVis;
                REAL arrowsW = paging ? 92.0f * s : 0.0f;
                SolidBrush lineBr(Color(32, 255, 255, 255));
                g.FillRectangle(&lineBr, lx, ly, std::max(0.0f, sw - 56.0f * s - arrowsW - lx), 1.0f * s);
                if (paging) {
                    for (int i = 0; i < 2; ++i) {
                        int id = i == 0 ? HIT_CAR_PREV : HIT_CAR_NEXT;
                        bool can = i == 0 ? g_scrollOffset > 0 : g_scrollOffset + g_cardsVis < total;
                        REAL ax = sw - 56.0f * s - 82.0f * s + i * 44.0f * s, ay = ly - 17.0f * s, aw = 36.0f * s, ah = 34.0f * s;
                        bool hv = can && g_hoverId == id;
                        SolidBrush ab(hv ? Color(54, 255, 255, 255) : Color(22, 255, 255, 255));
                        ui::FillRound(g, ax, ay, aw, ah, 6.0f * s, ab);
                        Pen apn(Color(can ? 74 : 26, 255, 255, 255), 1.0f * s);
                        ui::StrokeRound(g, ax, ay, aw, ah, 6.0f * s, apn);
                        Pen cp(Color(can ? 235 : 70, 255, 255, 255), 2.0f * s);
                        ui::Chevron(g, ax + aw / 2, ay + ah / 2, 5.5f * s, cp, i == 0 ? 1 : 2);
                        if (can) g_hitZones.push_back({id, RectF(ax, ay, aw, ah)});
                    }
                }

                Font nameF(&ff, 13.5f * s, FontStyleBold, UnitPoint);
                Font subF(&sf, std::max(9.4f, 9.8f * s), FontStyleRegular, UnitPoint);
                Font numF(&hf, 25.0f * s, FontStyleRegular, UnitPoint);
                Font badgeF(&hf, 7.8f * s, FontStyleRegular, UnitPoint);
                SolidBrush numBr(Color(28, 255, 255, 255));
                SolidBrush subBr(Color(202, 228, 226, 245));
                REAL cy0 = ly + 28.0f * s;
                for (int i = g_scrollOffset; i < std::min(total, g_scrollOffset + g_cardsVis); ++i) {
                    const ProfileInfo& p = g_profiles[i];
                    bool sel = i == g_selectedIdx;
                    float hv = g_animUi.GetHover(HIT_CARD_BASE + i);
                    REAL lift = sel ? 7.5f * s : 3.5f * hv * s;
                    REAL x = 56.0f * s + (i - g_scrollOffset) * (cardW + gap), y = cy0 - lift;
                    REAL cardRad = 14.0f * s;
                    if (sel || hv > 0.05f) {
                        const REAL gl[2] = {10.0f, 4.5f};
                        const int ga[2] = {
                            sel ? 18 : static_cast<int>(10 * hv),
                            sel ? 30 : static_cast<int>(18 * hv)
                        };
                        for (int k = 0; k < 2; ++k) {
                            std::unique_ptr<LinearGradientBrush> gb(ui::Vice(x, x + cardW, ga[k]));
                            ui::FillRound(g, x - gl[k] * s, y - gl[k] * s, cardW + 2 * gl[k] * s, cardH + 2 * gl[k] * s, (14.0f + gl[k]) * s, *gb);
                        }
                    }
                    SolidBrush cb(sel ? Color(240, 22, 16, 40) : Color(static_cast<BYTE>(192 + 34 * hv), 18, 14, 34));
                    ui::FillRound(g, x, y, cardW, cardH, cardRad, cb);
                    LinearGradientBrush hiBr(PointF(x, y), PointF(x + cardW, y + cardH), Color(static_cast<BYTE>(18 + 16 * hv), 255, 255, 255), Color(0, 255, 255, 255));
                    ui::FillRound(g, x, y, cardW, cardH, cardRad, hiBr);
                    if (sel) {
                        Pen bp(Color(165, 255, 255, 255), 1.5f * s);
                        ui::StrokeRound(g, x + 0.6f * s, y + 0.6f * s, cardW - 1.2f * s, cardH - 1.2f * s, cardRad, bp);
                        GraphicsPath clip;
                        ui::RoundPath(clip, x, y, cardW, cardH, cardRad);
                        g.SetClip(&clip);
                        std::unique_ptr<LinearGradientBrush> bb(ui::Vice(x, x + cardW));
                        g.FillRectangle(bb.get(), x, y, cardW, 2.5f * s);
                        g.ResetClip();
                    } else {
                        Pen bp(Color(static_cast<BYTE>(22 + 95 * hv), 255, 255, 255), 1.0f * s);
                        ui::StrokeRound(g, x, y, cardW, cardH, cardRad, bp);
                    }
                    wchar_t num[8];
                    swprintf(num, 8, L"%02d", i + 1);
                    REAL nw = ui::TextW(g, num, numF);
                    ui::Text(g, num, numF, x + cardW - nw - 14.0f * s, y + 10.0f * s, numBr);
                    ui::Text(g, ui::Ellipsize(g, p.name, nameF, cardW - 86.0f * s), nameF, x + 18.0f * s, y + 18.0f * s, whiteBr);
                    ui::Text(g, ui::Ellipsize(g, p.subText, subF, cardW - 36.0f * s), subF, x + 18.0f * s, y + 48.0f * s, subBr);
                    if (p.isActive || p.isEmpty) {
                        std::wstring bl = p.isActive ? T(L"SON OYNANAN") : T(L"YEN\x0130");
                        REAL bw = ui::TrackW(g, bl, badgeF, 1.3f * s) + 20.0f * s, bhh = 22.0f * s, bx = x + 18.0f * s, byy = y + cardH - 34.0f * s;
                        if (p.isActive) {
                            std::unique_ptr<LinearGradientBrush> pb(ui::Vice(bx, bx + bw));
                            ui::FillRound(g, bx, byy, bw, bhh, 11.0f * s, *pb);
                        } else {
                            SolidBrush pb(ui::A(ui::kCyan, 60));
                            ui::FillRound(g, bx, byy, bw, bhh, 11.0f * s, pb);
                        }
                        ui::Track(g, bl, badgeF, bx + 10.0f * s, byy + (bhh - badgeF.GetHeight(&g)) / 2, whiteBr, 1.3f * s);
                    }
                    g_hitZones.push_back({HIT_CARD_BASE + i, RectF(x, cy0 - 7.0f * s, cardW, cardH + 7.0f * s)});
                }
            }

            // ---------------- sag alt: Kozmos surumu / cekirdek guncellemesi
            {
                Font vf(&sf, std::max(9.2f, 9.4f * s), FontStyleRegular, UnitPoint);
                std::wstring vt = L"KOZMOS v" + kzpk::InstalledVersion(g_baseDir, KOZMOS_VERSION);
                if (!kz::S.updInstalled.empty()) vt += L"  \x2022  " + std::wstring(T(L"\x00C7" L"ekirdek")) + L" v" + kz::S.updInstalled;
                if (kz::S.updBusy) vt += L"  \x2022  " + kz::S.updBusyText;
                else if (kz::S.updAvailable) vt += T(L"  \x2022  YEN\x0130 S\x00DCR\x00DCM: v") + kz::S.updTarget;
                else if (!kz::S.updTarget.empty()) vt += T(L"  \x2022  G\x00FCncel");
                SolidBrush vb(kz::S.updAvailable ? ui::kPink : Color(192, 224, 222, 242));
                ui::Text(g, vt, vf, sw - 56.0f * s - ui::TextW(g, vt, vf), sh - 30.0f * s, vb);
            }

            // ---------------- pencereler (yeni hikaye / silme onayi / %100 hikaye)
            Font modTitleF(&hf, 15.0f * s, FontStyleRegular, UnitPoint);
            Font bodyF(&sf, std::max(10.5f, 11.2f * s), FontStyleRegular, UnitPoint);
            SolidBrush bodyBr(Color(225, 236, 234, 250));
            auto dimAll = [&]() {
                SolidBrush dim(Color(140, 8, 6, 16));
                g.FillRectangle(&dim, 0.0f, 0.0f, sw, sh);
                g_hitZones.clear();
            };
            if (g_uiState == UI_NEW_NAME || g_uiState == UI_CONFIRM_DEL) {
                dimAll();
                bool isNew = g_uiState == UI_NEW_NAME;
                bool show100 = isNew && Has100();
                REAL mw = 640.0f * s, mh = (isNew ? (show100 ? 376.0f : 300.0f) : 250.0f) * s, mx = (sw - mw) / 2, my = (sh - mh) / 2;
                ui::Panel(g, mx, my, mw, mh, s);
                REAL ix = mx + 40.0f * s;
                if (isNew) {
                    ui::Track(g, T(L"YEN\x0130 H\x0130K\x00C2YE OLU\x015ETUR"), modTitleF, ix, my + 36.0f * s, whiteBr, 2.0f * s);
                    REAL iy = my + 116.0f * s, iw = mw - 80.0f * s, ih = 56.0f * s;
                    if (show100) {
                        // nasil baslasin: sifirdan / %100 tamamlanmis hikaye
                        REAL segY = my + 82.0f * s, segH = 46.0f * s, segW = (iw - 12.0f * s) / 2;
                        const int ids[2] = {HIT_NEW_FRESH, HIT_NEW_100};
                        const wchar_t* labs[2] = {L"SIFIRDAN BA\x015ELA", L"%100 H\x0130K\x00C2YE"};
                        Font segF(&hf, 10.5f * s, FontStyleRegular, UnitPoint);
                        for (int k = 0; k < 2; ++k) {
                            REAL sx = ix + k * (segW + 12.0f * s);
                            bool on = (k == 1) == g_newFrom100, hv = g_hoverId == ids[k];
                            if (on) {
                                std::unique_ptr<LinearGradientBrush> sb(ui::Vice(sx, sx + segW));
                                ui::FillRound(g, sx, segY, segW, segH, 5.0f * s, *sb);
                            } else {
                                SolidBrush sb(hv ? Color(44, 255, 255, 255) : Color(18, 255, 255, 255));
                                ui::FillRound(g, sx, segY, segW, segH, 5.0f * s, sb);
                                Pen sp(Color(hv ? 120 : 52, 255, 255, 255), 1.0f * s);
                                ui::StrokeRound(g, sx, segY, segW, segH, 5.0f * s, sp);
                            }
                            std::wstring lt = T(labs[k]);
                            REAL tw = ui::TrackW(g, lt, segF, 1.6f * s);
                            ui::Track(g, lt, segF, sx + (segW - tw) / 2, segY + (segH - segF.GetHeight(&g)) / 2, whiteBr, 1.6f * s);
                            g_hitZones.push_back({ids[k], RectF(sx, segY, segW, segH)});
                        }
                        iy = my + 192.0f * s;
                    }
                    ui::Text(g, g_newFrom100 && show100 ? T(L"Profil ad\x0131 yaz (%100 tamamlanm\x0131\x015F hik\x00E2yeyle ba\x015Flar):")
                                                        : T(L"Profil ad\x0131 yaz (s\x0131" L"f\x0131rdan 1. g\x00F6rev ile ba\x015Flar):"),
                             bodyF, ix, iy - 34.0f * s, bodyBr);
                    SolidBrush inBr(Color(150, 0, 0, 0));
                    ui::FillRound(g, ix, iy, iw, ih, 5.0f * s, inBr);
                    Pen inPen(ui::A(ui::kCyan, 220), 1.6f * s);
                    ui::StrokeRound(g, ix, iy, iw, ih, 5.0f * s, inPen);
                    Font inF(&ff, 14.0f * s, FontStyleBold, UnitPoint);
                    if (g_newNameBuf.empty()) {
                        SolidBrush hintBr(Color(110, 255, 255, 255));
                        const wchar_t* ph = (g_newFrom100 && show100) ? T(L"Y\x00FCzde 100 Hik\x00E2ye") : T(L"\x00D6rn: Benim Hik\x00E2yem...");
                        g.DrawString(ph, -1, &inF, RectF(ix + 18.0f * s, iy, iw - 36.0f * s, ih), &sfLeftMid, &hintBr);
                    }
                    std::wstring disp = g_newNameBuf + (((GetTickCount64() / 500) % 2 == 0) ? L"|" : L"");
                    if (!g_newNameBuf.empty() || ((GetTickCount64() / 500) % 2 == 0))
                        g.DrawString(disp.c_str(), -1, &inF, RectF(ix + 18.0f * s, iy, iw - 36.0f * s, ih), &sfLeftMid, &whiteBr);
                    REAL by = my + mh - 92.0f * s, bh = 56.0f * s;
                    std::wstring okl = T(L"OLU\x015ETUR VE BA\x015ELAT");
                    Font pbF(&hf, 13.0f * s, FontStyleRegular, UnitPoint);
                    REAL okw = std::max(270.0f * s, ui::TrackW(g, okl, pbF, 2.2f * s) + 80.0f * s);
                    ui::PrimaryBtn(g, HIT_BTN_MODAL_OK, ix, by, okw, bh, okl, s, true);
                    ui::GhostBtn(g, HIT_BTN_MODAL_CANCEL, mx + mw - 40.0f * s - 170.0f * s, by, 170.0f * s, bh, T(L"\x0130PTAL"), s);
                } else {
                    std::wstring targetName = (g_selectedIdx >= 0 && g_selectedIdx < static_cast<int>(g_profiles.size())) ? g_profiles[g_selectedIdx].name : L"";
                    ui::Track(g, T(L"KAYIT S\x0130L\x0130NS\x0130N M\x0130?"), modTitleF, ix, my + 36.0f * s, whiteBr, 2.0f * s);
                    std::wstring desc = L"\"" + targetName + T(L"\" profili silinecek. Yede\x011Fi KAYIT BUL ile geri getirilebilir.");
                    g.DrawString(desc.c_str(), -1, &bodyF, RectF(ix, my + 80.0f * s, mw - 80.0f * s, 56.0f * s), nullptr, &bodyBr);
                    REAL by = my + mh - 92.0f * s, bh = 56.0f * s;
                    std::wstring dl = T(L"EVET, S\x0130L");
                    Font dbF(&hf, 11.0f * s, FontStyleRegular, UnitPoint);
                    ui::DangerBtn(g, HIT_BTN_MODAL_OK, ix, by, std::max(220.0f * s, ui::TrackW(g, dl, dbF, 1.6f * s) + 60.0f * s), bh, dl, s);
                    ui::GhostBtn(g, HIT_BTN_MODAL_CANCEL, mx + mw - 40.0f * s - 170.0f * s, by, 170.0f * s, bh, T(L"\x0130PTAL"), s);
                }
            }

            if (g_uiState == UI_PRELAUNCH_WARN) {
                dimAll();
                REAL mw = 680.0f * s, mh = 316.0f * s, mx = (sw - mw) / 2, my = (sh - mh) / 2;
                ui::Panel(g, mx, my, mw, mh, s);
                REAL ix = mx + 40.0f * s, iw = mw - 80.0f * s;
                ui::Track(g, T(L"BELLEK & DONANIM \x00D6N KONTROL\x00DC"), modTitleF, ix, my + 34.0f * s, whiteBr, 1.8f * s);
                wchar_t msg[360] = {};
                swprintf(msg, 360,
                    T(L"Fiziksel RAM (%llu GB) + Sanal Bellek toplam\x0131 (%llu GB), oyunun 21+ GB bellek y\x00FCk\x00FC i\x00E7in 36 GB s\x0131n\x0131r\x0131n\x0131n alt\x0131nda.\n\n"
                      L"S\x00FCr\x00FC\x015F s\x0131ras\x0131nda anl\x0131k donma ve %%100 bellek ta\x015Fmas\x0131n\x0131 \x00F6nlemek i\x00E7in tek t\x0131kla 24-32 GB SSD Sanal Bellek b\x00FCy\x00FCtme ve Windows Defender d\x0131\x015Flamas\x0131 uygulayabilirsin."),
                    g_prelaunchRamGB, g_prelaunchCommitGB);
                g.DrawString(msg, -1, &bodyF, RectF(ix, my + 78.0f * s, iw, 136.0f * s), nullptr, &bodyBr);
                REAL by = my + mh - 86.0f * s, bh = 52.0f * s;
                std::wstring fl = g_prelaunchFixing ? T(L"UYGULANIYOR...") : T(L"TEK TIKLA ONAR (Y\x00D6NET\x0130" L"C\x0130)");
                Font pfF(&hf, 11.2f * s, FontStyleRegular, UnitPoint);
                REAL fw = std::max(280.0f * s, ui::TrackW(g, fl, pfF, 1.6f * s) + 56.0f * s);
                ui::PrimaryBtn(g, HIT_PRELAUNCH_FIX, ix, by, fw, bh, fl, s, !g_prelaunchFixing);
                std::wstring sl = T(L"\x015E\x0130MD\x0130 GE\x00C7 VE BA\x015ELAT");
                REAL swB = std::max(220.0f * s, ui::TrackW(g, sl, pfF, 1.3f * s) + 40.0f * s);
                ui::GhostBtn(g, HIT_PRELAUNCH_SKIP, mx + mw - 40.0f * s - swB, by, swB, bh, sl, s);
            }

            if (g_uiState == UI_IMPORT) {
                dimAll();
                REAL mw = std::min(740.0f * s, sw - 80.0f * s), mh = 326.0f * s;
                REAL mx = (sw - mw) * 0.5f, my = (sh - mh) * 0.5f;
                ui::Panel(g, mx, my, mw, mh, s);
                REAL lx = mx + 40.0f * s, lw = mw - 80.0f * s;
                ui::Track(g, T(L"%100 H\x0130K\x00C2YE KAYDI"), modTitleF, lx, my + 34.0f * s, whiteBr, 2.0f * s);
                g.DrawString(T(L"T\x00FCm g\x00F6revlerin tamamland\x0131\x011F\x0131 haz\x0131r %100 hik\x00E2ye profilini buradan y\x00FCkleyebilir veya kald\x0131rabilirsin."),
                             -1, &bodyF, RectF(lx, my + 74.0f * s, lw, 46.0f * s), nullptr, &bodyBr);

                Font rowT(&ff, 13.5f * s, FontStyleBold, UnitPoint);
                Font rowS(&sf, std::max(10.0f, 10.6f * s), FontStyleRegular, UnitPoint);
                SolidBrush greenBr(Color(255, 120, 236, 158));
                int idx100 = Find100ProfileIdx();
                bool has100 = Has100();

                REAL ry = my + 128.0f * s, rowH = 92.0f * s;
                SolidBrush rb(Color(22, 255, 255, 255));
                ui::FillRound(g, lx, ry, lw, rowH, 12.0f * s, rb);
                Pen rp(Color(34, 255, 255, 255), 1.0f * s);
                ui::StrokeRound(g, lx, ry, lw, rowH, 12.0f * s, rp);
                std::unique_ptr<LinearGradientBrush> sb(ui::Vice(lx, lx + 4.0f * s));
                g.FillRectangle(sb.get(), lx, ry + 16.0f * s, 4.0f * s, rowH - 32.0f * s);

                ui::Text(g, T(L"Y\x00FCzde 100 Hik\x00E2ye"), rowT, lx + 24.0f * s, ry + 19.0f * s, whiteBr);
                std::wstring stLine;
                SolidBrush* stBrush = &bodyBr;
                if (idx100 >= 0) {
                    stLine = T(L"\x2714 Profillerinde y\x00FCkl\x00FC: ") + g_profiles[idx100].name;
                    stBrush = &greenBr;
                } else if (has100) {
                    stLine = T(L"Haz\x0131r paket mevcut  \x2022  Tek t\x0131kla profil olarak eklenir");
                } else {
                    stLine = T(L"Haz\x0131r %100 kay\x0131t paketi bulunamad\x0131");
                    stBrush = &mutedBr;
                }
                ui::Text(g, ui::Ellipsize(g, stLine, rowS, lw - 240.0f * s), rowS, lx + 24.0f * s, ry + 50.0f * s, *stBrush);

                REAL bw = 186.0f * s, bh = 48.0f * s, bx = lx + lw - bw - 20.0f * s, bby = ry + (rowH - bh) * 0.5f;
                if (idx100 >= 0) {
                    if (g_profiles.size() > 1) {
                        ui::DangerBtn(g, HIT_IMP_PICK, bx, bby, bw, bh, T(L"KALDIR"), s);
                    } else {
                        SolidBrush lb(Color(40, 255, 255, 255));
                        ui::FillRound(g, bx, bby, bw, bh, 10.0f * s, lb);
                        g.DrawString(T(L"TEK PROF\x0130L"), -1, &rowS, RectF(bx, bby, bw, bh), &sfCenter, &mutedBr);
                    }
                } else if (has100) {
                    ui::PrimaryBtn(g, HIT_IMP_ALL, bx, bby, bw, bh, T(L"Y\x00DCKLE"), s, false, true);
                }

                REAL fby = my + mh - 80.0f * s, fbh = 50.0f * s;
                ui::GhostBtn(g, HIT_IMP_CLOSE, lx + lw - 180.0f * s, fby, 180.0f * s, fbh, T(L"KAPAT"), s);
            }

            ui::Toast(g, sw, s);

            // ---------------- dil listesi (en ustte, tiklamalari once o alir)
            if (g_langOpen && g_uiState == UI_SELECT) {
                REAL rowH = 44.0f * s, lw = std::max(260.0f * s, langR - langL + 40.0f * s);
                REAL lx = langR - lw + 10.0f * s, ly = navMid + 34.0f * s;
                REAL lh = rowH * kzl::L__COUNT + 54.0f * s;
                ui::Panel(g, lx, ly, lw, lh, s);
                g_hitZones.push_back({HIT_LANG_BASE + 99, RectF(lx, ly, lw, lh)});  // panelin bosluklari: liste acik kalir
                Font capF(&hf, 8.0f * s, FontStyleRegular, UnitPoint);
                SolidBrush capBr(Color(150, 255, 255, 255));
                ui::Track(g, ui::Upper(T(L"D\x0130L")) + L" / LANGUAGE", capF, lx + 20.0f * s, ly + 18.0f * s, capBr, 2.4f * s);
                FontFamily zf(L"Microsoft YaHei UI");
                Font rowF(&ff, 11.5f * s, FontStyleBold, UnitPoint);
                Font zF(&zf, 11.5f * s, FontStyleBold, UnitPoint);
                for (int i = 0; i < kzl::L__COUNT; ++i) {
                    REAL ry = ly + 44.0f * s + rowH * i;
                    bool cur = (i == kzl::g_lang), hov = (g_hoverId == HIT_LANG_BASE + i);
                    if (cur) {
                        std::unique_ptr<LinearGradientBrush> rb(ui::Vice(lx + 8.0f * s, lx + lw - 8.0f * s, 210));
                        ui::FillRound(g, lx + 8.0f * s, ry + 3.0f * s, lw - 16.0f * s, rowH - 6.0f * s, 5.0f * s, *rb);
                    } else if (hov) {
                        SolidBrush rb(Color(36, 255, 255, 255));
                        ui::FillRound(g, lx + 8.0f * s, ry + 3.0f * s, lw - 16.0f * s, rowH - 6.0f * s, 5.0f * s, rb);
                    }
                    g_hitZones.push_back({HIT_LANG_BASE + i, RectF(lx + 8.0f * s, ry, lw - 16.0f * s, rowH)});
                    const Font& nf = (i == kzl::L_ZH) ? zF : rowF;
                    g.DrawString(kzl::kNames[i], -1, &nf, RectF(lx + 24.0f * s, ry, lw - 80.0f * s, rowH), &sfLeftMid, &whiteBr);
                    if (cur) {
                        Pen ck(Color(255, 255, 255, 255), 2.2f * s);
                        ui::CheckIcon(g, lx + lw - 34.0f * s, ry + rowH / 2, 6.0f * s, ck);
                    }
                }
            }
        }
        if (g_introActive) {
            float it = static_cast<float>(GetTickCount64() - g_introStartTick) / static_cast<float>(kIntroMs);
            if (it >= 1.0f) {
                g_introActive = false;
            } else {
                g_hitZones.clear();
                kzfx::DrawIntroSplash(g, g_introImg, sw, sh, s, it, T(L"Atlamak i\x00E7in t\x0131kla"));
            }
        }
    }

    BitBlt(hdcWin, 0, 0, g_scrW, g_scrH, g_backDc, 0, 0, SRCCOPY);
}
