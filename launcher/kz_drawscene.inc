static void DrawScene(HWND hwnd, HDC hdcWin) {
    (void)hwnd;
    g_hitZones.clear();

    HDC srcBg = (g_uiState == UI_LOADING) ? g_bgLoadDc : g_bgMenuDc;
    BitBlt(g_backDc, 0, 0, g_scrW, g_scrH, srcBg, 0, 0, SRCCOPY);

    {
        Graphics g(g_backDc);
        g.SetSmoothingMode(SmoothingModeAntiAlias);
        g.SetTextRenderingHint(TextRenderingHintClearTypeGridFit);
        g.SetInterpolationMode(InterpolationModeHighQualityBicubic);

        REAL sw = static_cast<REAL>(g_scrW), sh = static_cast<REAL>(g_scrH), s = g_scale;
        FontFamily df(ui::DisplayFamily()), bf(ui::BodyFamily());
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
            kzfx::DrawShimmerHollowKStar(g, cx, cy, 106.0f * s, s, g_animPhase, 1.0f);

            REAL ty = cy + 78.0f * s;
            if (g_selectedIdx >= 0 && g_selectedIdx < static_cast<int>(g_profiles.size())) {
                Font pF(&df, 16.0f * s, FontStyleBold, UnitPoint);
                std::wstring nm = ui::Ellipsize(g, g_profiles[g_selectedIdx].name, pF, sw * 0.55f);
                g.DrawString(nm.c_str(), -1, &pF, RectF(0.0f, ty, sw, 28.0f * s), &sfCenter, &textBr);
                ty += 30.0f * s;
            }

            SolidBrush loadTxtBr(Color(255, 210, 215, 226));
            Font lf(&bf, std::max(10.0f, 10.6f * s), FontStyleBold, UnitPoint);
            g.DrawString(T(g_loadText.c_str()), -1, &lf, RectF(0.0f, ty, sw, 24.0f * s), &sfCenter, &loadTxtBr);
            ty += 34.0f * s;

            // Matching rounded amber-gold gliding progress bar
            REAL barW = 320.0f * s, barH = std::max(7.0f, 9.5f * s);
            REAL barX = cx - barW * 0.5f;
            SolidBrush trk(Color(255, 27, 31, 41));
            SolidBrush amberBr(Color(255, 229, 160, 36));
            ui::FillRound(g, barX, ty, barW, barH, barH * 0.5f, trk);
            REAL segW = barW * 0.36f;
            float phase = fmodf(g_animPhase * 0.85f, 1.0f);
            REAL segX = barX - segW + (barW + segW) * phase;
            GraphicsState st = g.Save();
            g.SetClip(RectF(barX, ty - 1.0f, barW, barH + 2.0f));
            ui::FillRound(g, segX, ty, segW, barH, barH * 0.5f, amberBr);
            g.Restore(st);
        } else {
            // ================= MINIMALIST ORIGINAL SHELL =================
            const REAL topBarH = 38.0f * s;
            const REAL sideW = 208.0f * s;

            std::wstring pageTitle = T(L"Oyna");
            if (g_uiState == UI_SETTINGS) {
                pageTitle = (kz::S.tab == kz::T_DESTEK) ? std::wstring(T(L"Destek")) : std::wstring(T(L"Ayarlar"));
            } else if (g_navPage == NAV_SAVES) {
                pageTitle = T(L"Kay\u0131tlar");
            } else if (g_navPage == NAV_MODS) {
                pageTitle = T(L"Modlar");
            }

            // Quiet top bar breadcrumb + flat window controls
            {
                Font tbF(&bf, std::max(9.4f, 9.8f * s), FontStyleRegular, UnitPoint);
                Font tbBold(&bf, std::max(9.4f, 9.8f * s), FontStyleBold, UnitPoint);
                REAL tx = 18.0f * s;
                ui::DrawKozmosMark(g, g_introImg, tx, (topBarH - 16.0f * s) * 0.5f, 16.0f * s);
                tx += 24.0f * s;
                ui::Text(g, L"Kozmos", tbBold, tx, (topBarH - tbBold.GetHeight(&g)) * 0.5f - 0.5f, subBr);
                tx += ui::TextW(g, L"Kozmos", tbBold) + 8.0f * s;
                ui::Text(g, L"/", tbF, tx, (topBarH - tbF.GetHeight(&g)) * 0.5f - 0.5f, dimBr);
                tx += ui::TextW(g, L"/", tbF) + 8.0f * s;
                ui::Text(g, pageTitle, tbF, tx, (topBarH - tbF.GetHeight(&g)) * 0.5f - 0.5f, textBr);

                REAL cw = 32.0f * s, ch = 26.0f * s, cyW = (topBarH - ch) * 0.5f;
                ui::WinCtrlBtn(g, HIT_WIN_MIN, sw - cw * 2 - 12.0f * s, cyW, cw, ch, 0, s, false);
                ui::WinCtrlBtn(g, HIT_WIN_CLOSE, sw - cw - 8.0f * s, cyW, cw, ch, 3, s, true);
            }

            // Left Rail with subtle vertical ambient plum-indigo depth wash
            {
                LinearGradientBrush sBg(PointF(0.0f, topBarH), PointF(0.0f, sh),
                                        Color(255, 19, 20, 28), Color(255, 18, 15, 24));
                g.FillRectangle(&sBg, 0.0f, topBarH, sideW, sh - topBarH);
                SolidBrush sLine(Color(255, 38, 43, 56));
                g.FillRectangle(&sLine, sideW - 1.0f, topBarH, 1.0f, sh - topBarH);
            }

            // Top-left Brand Header with Kozmos K-star emblem
            REAL sy = topBarH + 18.0f * s;
            {
                REAL lx = 18.0f * s;
                ui::DrawKozmosMark(g, g_introImg, lx, sy + 1.0f * s, 30.0f * s);
                lx += 40.0f * s;
                Font brF(&df, 13.0f * s, FontStyleBold, UnitPoint);
                Font verF(&bf, std::max(7.6f, 8.0f * s), FontStyleRegular, UnitPoint);
                ui::Text(g, L"Kozmos", brF, lx, sy - 1.0f * s, textBr);
                std::wstring curV = L"v" + kzpk::InstalledVersion(g_baseDir, KOZMOS_VERSION);
                ui::Text(g, curV, verF, lx, sy + 19.0f * s, dimBr);

                bool hasGhUpd = kz::S.ghRel.ok && kz::S.ghRel.updateAvailable && !kz::S.ghRel.zipUrl.empty();
                if (hasGhUpd || kz::S.pkgRestart) {
                    g.FillEllipse(&goldBr, sideW - 22.0f * s, sy + 13.0f * s, 6.0f * s, 6.0f * s);
                }
                g_hitZones.push_back({HIT_BTN_UPDATE, RectF(10.0f * s, sy, sideW - 20.0f * s, 36.0f * s)});
                sy += 52.0f * s;
            }

            // Grouped, high-readability navigation
            Font secF(&bf, std::max(8.0f, 8.4f * s), FontStyleBold, UnitPoint);
            SolidBrush secBr(Color(255, 128, 136, 154));
            SolidBrush navOffBr(Color(255, 194, 201, 214));
            SolidBrush navHovBr(Color(255, 245, 247, 250));
            SolidBrush accentBr(ui::Theme().soft);
            Font navF(&bf, std::max(10.2f, 10.8f * s), FontStyleBold, UnitPoint);
            Font navInactiveF(&bf, std::max(10.2f, 10.8f * s), FontStyleRegular, UnitPoint);
            auto navHeader = [&](const wchar_t* title) {
                ui::Text(g, T(title), secF, 18.0f * s, sy + 4.0f * s, secBr);
                sy += 22.0f * s;
            };
            auto navItem = [&](int id, const wchar_t* label, int iconKind, bool active, bool badge = false) {
                REAL nx = 12.0f * s, nw = sideW - 24.0f * s, nh = 38.0f * s;
                float hv = g_animUi.GetHover(id);
                if (active) {
                    SolidBrush ab(Color(255, 33, 38, 52));
                    Pen ap(Color(255, 56, 64, 86), 1.0f);
                    ui::FillRound(g, nx, sy, nw, nh, 7.0f * s, ab);
                    ui::StrokeRound(g, nx, sy, nw, nh, 7.0f * s, ap);
                    ui::FillRound(g, nx, sy + 8.0f * s, 3.0f * s, nh - 16.0f * s, 1.5f * s, accentBr);
                } else if (hv > 0.04f) {
                    SolidBrush hb(Color(static_cast<BYTE>(255 * hv), 27, 31, 42));
                    ui::FillRound(g, nx, sy, nw, nh, 7.0f * s, hb);
                }
                Pen ip(active ? Color(255, 255, 255, 255) : (hv > 0.2f ? Color(255, 242, 244, 248) : Color(255, 170, 179, 196)), 1.4f * s);
                ip.SetLineCap(LineCapRound, LineCapRound, DashCapFlat);
                ui::NavIcon(g, nx + 18.0f * s, sy + nh * 0.5f, 6.4f * s, ip, iconKind);
                g.DrawString(T(label), -1, active ? &navF : &navInactiveF,
                             RectF(nx + 36.0f * s, sy, nw - 50.0f * s, nh), &sfLeftMid,
                             active ? &textBr : (hv > 0.2f ? &navHovBr : &navOffBr));
                if (badge) {
                    g.FillEllipse(&goldBr, nx + nw - 15.0f * s, sy + (nh - 6.0f * s) * 0.5f, 6.0f * s, 6.0f * s);
                }
                g_hitZones.push_back({id, RectF(nx, sy, nw, nh)});
                sy += nh + 4.0f * s;
            };

            bool isHome = (g_uiState == UI_SELECT && g_navPage == NAV_HOME);
            bool isSaves = (g_uiState == UI_SELECT && g_navPage == NAV_SAVES);
            bool isMods = (g_uiState == UI_SELECT && g_navPage == NAV_MODS);
            bool isSet = (g_uiState == UI_SETTINGS && kz::S.tab != kz::T_DESTEK);
            bool isSup = (g_uiState == UI_SETTINGS && kz::S.tab == kz::T_DESTEK);
            bool hasUpdBadge = kz::S.updAvailable || (kz::S.ghRel.ok && kz::S.ghRel.updateAvailable) || kz::S.pkgRestart;

            navHeader(L"OYUN");
            navItem(HIT_NAV_HOME, L"Oyna", 0, isHome);
            sy += 8.0f * s;
            navHeader(L"K\u00DCT\u00DCPHANE");
            navItem(HIT_NAV_SAVES, L"Kay\u0131tlar", 1, isSaves);
            navItem(HIT_NAV_MODS, L"Modlar", 2, isMods);
            sy += 8.0f * s;
            navHeader(L"D\u0130\u011EER");
            navItem(HIT_BTN_SETTINGS, L"Ayarlar", 4, isSet, hasUpdBadge);
            navItem(HIT_BTN_SUPPORT, L"Destek", 9, isSup);

            // Bottom utility bar above hairline
            REAL footY = sh - 46.0f * s;
            {
                SolidBrush div(Color(255, 30, 33, 43));
                g.FillRectangle(&div, 12.0f * s, footY - 10.0f * s, sideW - 24.0f * s, 1.0f);

                REAL rH = 30.0f * s, rx = 12.0f * s;
                float ghv = g_animUi.GetHover(HIT_BTN_GITHUB);
                Color gBgC(255, static_cast<BYTE>(24 + 10 * ghv), static_cast<BYTE>(27 + 11 * ghv), static_cast<BYTE>(34 + 15 * ghv));
                Color gBdC(255, static_cast<BYTE>(43 + 22 * ghv), static_cast<BYTE>(48 + 23 * ghv), static_cast<BYTE>(61 + 28 * ghv));
                SolidBrush gBg(gBgC); Pen gBd(gBdC, 1.0f);
                ui::FillRound(g, rx, footY, 30.0f * s, rH, 7.0f * s, gBg);
                ui::StrokeRound(g, rx, footY, 30.0f * s, rH, 7.0f * s, gBd);
                ui::GitHubIcon(g, rx + 15.0f * s, footY + rH * 0.5f, 7.8f * s, Color(255, 220, 224, 234), gBgC);
                g_hitZones.push_back({HIT_BTN_GITHUB, RectF(rx, footY, 30.0f * s, rH)});

                ui::DiscordBtn(g, HIT_BTN_DISCORD, rx + 36.0f * s, footY, sideW - 102.0f * s, rH, L"Discord", s);

                REAL lx = sideW - 48.0f * s, lw = 36.0f * s;
                float lhv = g_animUi.GetHover(HIT_BTN_LANG);
                SolidBrush lBg(Color(255, static_cast<BYTE>(24 + 10 * lhv), static_cast<BYTE>(27 + 11 * lhv), static_cast<BYTE>(34 + 15 * lhv)));
                Pen lBd(Color(255, static_cast<BYTE>(43 + 22 * lhv), static_cast<BYTE>(48 + 23 * lhv), static_cast<BYTE>(61 + 28 * lhv)), 1.0f);
                ui::FillRound(g, lx, footY, lw, rH, 7.0f * s, lBg);
                ui::StrokeRound(g, lx, footY, lw, rH, 7.0f * s, lBd);
                Font codeF(&bf, std::max(7.6f, 8.0f * s), FontStyleBold, UnitPoint);
                std::wstring code = ui::Upper(kz::W(kzl::kCodes[kzl::g_lang]).substr(0, 2));
                g.DrawString(code.c_str(), -1, &codeF, RectF(lx, footY, lw, rH), &sfCenter, &textBr);
                g_hitZones.push_back({HIT_BTN_LANG, RectF(lx, footY, lw, rH)});
            }

            // ================= MAIN CONTENT AREA =================
            const REAL padX = 28.0f * s;
            const REAL padY = 24.0f * s;
            const REAL px = sideW + padX;
            const REAL py = topBarH + padY;
            const REAL pw = sw - px - padX;
            const REAL ph = sh - py - padY;

            if (g_uiState == UI_SETTINGS) {
                DrawSettings(g, px, py, pw, ph, s);
            } else if (g_navPage == NAV_MODS) {
                DrawModsCatalog(g, px, py, pw, ph, s);
            } else if (g_navPage == NAV_SAVES) {
                // Dedicated Saves Page (2-col profile grid + right inspector)
                Font titleF(&df, 20.0f * s, FontStyleBold, UnitPoint);
                Font subF(&bf, std::max(9.0f, 9.4f * s), FontStyleRegular, UnitPoint);
                Font nameF(&bf, 10.6f * s, FontStyleBold, UnitPoint);
                Font metaF(&bf, std::max(8.2f, 8.6f * s), FontStyleRegular, UnitPoint);
                Font btnF(&bf, 9.0f * s, FontStyleBold, UnitPoint);
                ui::Text(g, T(L"Kay\u0131tlar"), titleF, px, py - 2.0f * s, textBr);
                ui::Text(g, T(L"Hik\u00E2ye profillerini y\u00F6net, %100 kay\u0131t y\u00FCkle veya yedek al"), subF, px, py + 28.0f * s, subBr);

                ui::PrimaryBtn(g, HIT_BTN_NEW, px + pw - 144.0f * s, py + 2.0f * s, 144.0f * s, 36.0f * s, T(L"+ Yeni Profil"), s);

                REAL by = py + 58.0f * s, bh = ph - 58.0f * s;
                REAL insW = std::min(308.0f * s, pw * 0.33f);
                REAL grW = pw - insW - 16.0f * s;
                REAL gap = 12.0f * s, cW = (grW - gap) * 0.5f, cH = 88.0f * s;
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
                        Color bd = sel ? ui::kGold : Color(255, static_cast<BYTE>(35 + 22 * hv), static_cast<BYTE>(39 + 24 * hv), static_cast<BYTE>(49 + 28 * hv));
                        ui::GlassCard(g, x, y, cW, cH, 9.0f * s, 255, &bd);
                        g.DrawString(ui::Ellipsize(g, p.name, nameF, cW - 64.0f * s).c_str(), -1, &nameF,
                                     RectF(x + 16.0f * s, y + 14.0f * s, cW - 64.0f * s, 22.0f * s), &sfLeftMid, &textBr);
                        g.DrawString(ui::Ellipsize(g, p.subText, metaF, cW - 32.0f * s).c_str(), -1, &metaF,
                                     RectF(x + 16.0f * s, y + 38.0f * s, cW - 32.0f * s, 18.0f * s), &sfLeftMid, &subBr);
                        if (p.isActive || p.isEmpty) {
                            std::wstring bl = p.isActive ? T(L"Son Oynanan") : T(L"Yeni");
                            Font bfPill(&bf, std::max(7.4f, 7.6f * s), FontStyleBold, UnitPoint);
                            REAL bw = ui::TextW(g, bl, bfPill) + 14.0f * s;
                            SolidBrush pb(p.isActive ? Color(36, 223, 170, 98) : Color(32, 74, 201, 134));
                            ui::FillRound(g, x + 16.0f * s, y + cH - 25.0f * s, bw, 17.0f * s, 4.5f * s, pb);
                            g.DrawString(bl.c_str(), -1, &bfPill, RectF(x + 16.0f * s, y + cH - 25.0f * s, bw, 17.0f * s), &sfCenter, p.isActive ? &goldBr : &greenBr);
                        }
                        wchar_t num[8]; swprintf(num, 8, L"%02d", idx + 1);
                        ui::Text(g, num, metaF, x + cW - 34.0f * s, y + 16.0f * s, dimBr);
                        g_hitZones.push_back({hid, RectF(x, y, cW, cH)});
                    }
                }

                // Right Inspector Card
                REAL ix = px + grW + 16.0f * s;
                ui::GlassCard(g, ix, by, insW, bh, 10.0f * s);
                const ProfileInfo* selP = (g_selectedIdx >= 0 && g_selectedIdx < total) ? &g_profiles[g_selectedIdx] : nullptr;
                REAL ipad = 20.0f * s, iy = by + ipad;
                ui::Eyebrow(g, selP && selP->isActive ? T(L"SON OYNANAN") : T(L"SE\u00C7\u0130L\u0130 PROF\u0130L"), ix + ipad, iy, s, false);
                iy += 22.0f * s;
                Font bigP(&df, 15.0f * s, FontStyleBold, UnitPoint);
                ui::Text(g, ui::Ellipsize(g, selP ? selP->name : L"-", bigP, insW - ipad * 2), bigP, ix + ipad, iy, textBr);
                iy += 28.0f * s;
                ui::Text(g, ui::Ellipsize(g, selP ? selP->subText : L"", metaF, insW - ipad * 2), metaF, ix + ipad, iy, subBr);
                iy += 30.0f * s;
                if (selP) {
                    ui::PrimaryBtn(g, HIT_BTN_CONT, ix + ipad, iy, insW - ipad * 2, 40.0f * s, selP->isEmpty ? T(L"Ba\u015Flat") : T(L"Devam Et"), s, true);
                    iy += 48.0f * s;
                    if (total > 1) {
                        ui::GhostBtn(g, HIT_BTN_DEL, ix + ipad, iy, insW - ipad * 2, 34.0f * s, T(L"Profili Sil"), s, true);
                        iy += 44.0f * s;
                    }
                }
                SolidBrush dv(Color(255, 32, 36, 46));
                g.FillRectangle(&dv, ix + ipad, iy, insW - ipad * 2, 1.0f);
                iy += 14.0f * s;
                auto actBtn = [&](int id, const wchar_t* lbl) {
                    float hv = g_animUi.GetHover(id);
                    SolidBrush ab(Color(255, static_cast<BYTE>(24 + 10 * hv), static_cast<BYTE>(27 + 11 * hv), static_cast<BYTE>(34 + 15 * hv)));
                    Pen ap(Color(255, static_cast<BYTE>(40 + 20 * hv), static_cast<BYTE>(45 + 20 * hv), static_cast<BYTE>(57 + 24 * hv)), 1.0f);
                    ui::FillRound(g, ix + ipad, iy, insW - ipad * 2, 34.0f * s, 7.0f * s, ab);
                    ui::StrokeRound(g, ix + ipad, iy, insW - ipad * 2, 34.0f * s, 7.0f * s, ap);
                    g.DrawString(T(lbl), -1, &btnF, RectF(ix + ipad, iy, insW - ipad * 2, 34.0f * s), &sfCenter, &textBr);
                    g_hitZones.push_back({id, RectF(ix + ipad, iy, insW - ipad * 2, 34.0f * s)});
                    iy += 42.0f * s;
                };
                actBtn(HIT_BTN_FIND, L"%100 Kay\u0131t Y\u00FCkle / Kald\u0131r");
                actBtn(HIT_SAVES_BACKUP, L"H\u0131zl\u0131 Yedek Al");
                actBtn(HIT_SAVES_RESTORE, L"Yedekten Geri Y\u00FCkle");
                actBtn(HIT_BTN_SAVES_DIR, L"Kay\u0131t Klas\u00F6r\u00FCn\u00FC A\u00E7");
            } else {
                // ================= ORIGINAL MINIMALIST HOME (no art_hero.jpg) =================
                const REAL gap = 16.0f * s;
                const REAL heroH = std::max(210.0f * s, std::min(264.0f * s, ph * 0.40f));
                int total = static_cast<int>(g_profiles.size());
                const ProfileInfo* p = (g_selectedIdx >= 0 && g_selectedIdx < total) ? &g_profiles[g_selectedIdx] : nullptr;
                std::wstring curV = kzpk::InstalledVersion(g_baseDir, KOZMOS_VERSION);
                std::wstring coreV = kz::S.updInstalled.empty() ? std::wstring(L"0.8.1") : kz::S.updInstalled;

                // Top Full-Width Launch Card
                {
                    ui::GlassCard(g, px, py, pw, heroH, 10.0f * s);
                    // Faint K-star watermark on right (pure brand mark, zero photo)
                    GraphicsPath clip; ui::RoundPath(clip, px, py, pw, heroH, 10.0f * s);
                    GraphicsState st = g.Save();
                    g.SetClip(&clip);
                    REAL wmSz = 148.0f * s;
                    REAL wmH = wmSz * (272.0f / 284.0f);
                    ui::DrawKozmosMark(g, g_introImg, px + pw - wmSz - 28.0f * s, py + (heroH - wmH) * 0.5f, wmSz, 0.055f);
                    g.Restore(st);

                    REAL lx = px + 30.0f * s, ly = py + 24.0f * s;
                    Font metaF(&bf, std::max(8.4f, 8.8f * s), FontStyleRegular, UnitPoint);
                    Font metaBold(&bf, std::max(8.4f, 8.8f * s), FontStyleBold, UnitPoint);
                    g.FillEllipse(&greenBr, lx, ly + 5.0f * s, 6.5f * s, 6.5f * s);
                    ui::Text(g, T(L"Haz\u0131r"), metaBold, lx + 13.0f * s, ly, subBr);
                    if (kz::S.lastPlayFps > 0) {
                        REAL rxP = lx + 13.0f * s + ui::TextW(g, T(L"Haz\u0131r"), metaBold) + 14.0f * s;
                        wchar_t fBuf[64]{};
                        swprintf(fBuf, 64, T(L"Son Oturum: ~%d temel FPS"), kz::S.lastPlayFps);
                        REAL fW = ui::TextW(g, fBuf, metaF) + 18.0f * s;
                        SolidBrush fBg(Color(255, 26, 30, 40));
                        Pen fBd(Color(255, 48, 54, 70), 1.0f);
                        ui::FillRound(g, rxP, ly - 2.0f * s, fW, 20.0f * s, 10.0f * s, fBg);
                        ui::StrokeRound(g, rxP, ly - 2.0f * s, fW, 20.0f * s, 10.0f * s, fBd);
                        g.DrawString(fBuf, -1, &metaF, RectF(rxP + 9.0f * s, ly - 2.0f * s, fW - 14.0f * s, 20.0f * s), &sfLeftMid, &textBr);
                    }
                    std::wstring verMeta = L"VODKA " + coreV + L"  \u2022  Kozmos v" + curV;
                    g.DrawString(verMeta.c_str(), -1, &metaF, RectF(lx, ly - 1.0f * s, pw - 60.0f * s, 20.0f * s), &sfRightMid, &dimBr);

                    Font hTitle(&df, 26.0f * s, FontStyleBold, UnitPoint);
                    Font hSub(&bf, std::max(9.6f, 10.0f * s), FontStyleRegular, UnitPoint);
                    std::wstring title = ui::Ellipsize(g, p ? p->name : std::wstring(T(L"Yeni Hik\u00E2ye")), hTitle, pw - 210.0f * s);
                    REAL midY = py + heroH * 0.31f;
                    ui::Text(g, title, hTitle, lx, midY, textBr);
                    std::wstring sub = p ? p->subText : std::wstring(T(L"Yeni hik\u00E2ye ba\u015Flat veya mevcut bir kay\u0131t se\u00E7"));
                    ui::Text(g, ui::Ellipsize(g, sub, hSub, pw - 210.0f * s), hSub, lx, midY + 42.0f * s, subBr);

                    REAL by = py + heroH - 64.0f * s, bh = 42.0f * s, bx = lx;
                    std::wstring pl = (p && !p->isEmpty) ? T(L"Devam Et") : T(L"Ba\u015Flat");
                    ui::PrimaryBtn(g, HIT_BTN_CONT, bx, by, 186.0f * s, bh, pl, s, true);
                    bx += 198.0f * s;
                    ui::GhostBtn(g, HIT_BTN_NEW, bx, by, 140.0f * s, bh, T(L"Yeni Hik\u00E2ye"), s);
                    bx += 152.0f * s;
                    ui::GhostBtn(g, HIT_NAV_SAVES, bx, by, 122.0f * s, bh, T(L"Kay\u0131tlar"), s);
                }

                // Bottom 2-Column Workspace
                const REAL rowY = py + heroH + gap;
                const REAL rowH = ph - heroH - gap;
                const REAL leftW = (pw - gap) * 0.56f;
                const REAL rightW = pw - gap - leftW;
                const REAL rx = px + leftW + gap;

                Font cHeadF(&df, 11.4f * s, FontStyleBold, UnitPoint);
                Font linkF(&bf, std::max(8.4f, 8.6f * s), FontStyleBold, UnitPoint);
                Font rowNameF(&bf, std::max(9.4f, 9.8f * s), FontStyleBold, UnitPoint);
                Font rowSubF(&bf, std::max(8.0f, 8.4f * s), FontStyleRegular, UnitPoint);

                // Left Top: Profiller (up to 3 quick-switch rows)
                const REAL keysH = std::min(104.0f * s, std::max(84.0f * s, rowH * 0.28f));
                const REAL profH = rowH - keysH - gap;
                {
                    ui::GlassCard(g, px, rowY, leftW, profH, 10.0f * s);
                    ui::Text(g, T(L"Profiller"), cHeadF, px + 22.0f * s, rowY + 16.0f * s, textBr);
                    REAL lnkW = ui::TextW(g, T(L"T\u00FCm\u00FCn\u00FC G\u00F6r"), linkF) + 12.0f * s;
                    float lhv = g_animUi.GetHover(HIT_NAV_SAVES);
                    SolidBrush lBr(lhv > 0.1f ? ui::kText : ui::kGold);
                    g.DrawString(T(L"T\u00FCm\u00FCn\u00FC G\u00F6r"), -1, &linkF,
                                 RectF(px + leftW - 22.0f * s - lnkW, rowY + 14.0f * s, lnkW, 24.0f * s), &sfRightMid, &lBr);
                    g_hitZones.push_back({HIT_NAV_SAVES, RectF(px + leftW - 22.0f * s - lnkW, rowY + 12.0f * s, lnkW, 28.0f * s)});

                    REAL pTop = rowY + 48.0f * s;
                    REAL pGap = 6.0f * s;
                    REAL availH = profH - 60.0f * s;
                    int maxShow = std::min(3, std::min(total, std::max(1, static_cast<int>((availH + pGap) / (46.0f * s + pGap)))));
                    REAL itemH = std::min(52.0f * s, (availH - pGap * std::max(0, maxShow - 1)) / std::max(1, maxShow));
                    for (int i = 0; i < maxShow; ++i) {
                        const ProfileInfo& pr = g_profiles[i];
                        bool sel = (i == g_selectedIdx);
                        int hid = HIT_CARD_BASE + i;
                        float hv = g_animUi.GetHover(hid);
                        REAL iy = pTop + i * (itemH + pGap);
                        Color bgC = sel ? Color(255, 25, 28, 35) : (hv > 0.04f ? Color(255, 22, 25, 31) : Color(0, 0, 0, 0));
                        SolidBrush ib(bgC);
                        ui::FillRound(g, px + 14.0f * s, iy, leftW - 28.0f * s, itemH, 7.0f * s, ib);
                        if (sel) {
                            Pen sp(Color(255, 48, 53, 66), 1.0f);
                            ui::StrokeRound(g, px + 14.0f * s, iy, leftW - 28.0f * s, itemH, 7.0f * s, sp);
                        }
                        REAL dotX = px + 28.0f * s;
                        if (sel) g.FillEllipse(&goldBr, dotX, iy + (itemH - 6.5f * s) * 0.5f, 6.5f * s, 6.5f * s);
                        else { SolidBrush d(Color(255, 58, 63, 76)); g.FillEllipse(&d, dotX, iy + (itemH - 5.5f * s) * 0.5f, 5.5f * s, 5.5f * s); }
                        REAL tx = px + 46.0f * s, tw = leftW - 140.0f * s;
                        g.DrawString(ui::Ellipsize(g, pr.name, rowNameF, tw).c_str(), -1, &rowNameF,
                                     RectF(tx, iy + 5.0f * s, tw, itemH * 0.48f), &sfLeftMid, &textBr);
                        g.DrawString(ui::Ellipsize(g, pr.subText, rowSubF, tw).c_str(), -1, &rowSubF,
                                     RectF(tx, iy + itemH * 0.48f, tw, itemH * 0.42f), &sfLeftMid, &subBr);
                        if (pr.isActive) {
                            g.DrawString(T(L"Aktif"), -1, &rowSubF,
                                         RectF(px + leftW - 84.0f * s, iy, 56.0f * s, itemH), &sfRightMid, &goldBr);
                        }
                        g_hitZones.push_back({hid, RectF(px + 14.0f * s, iy, leftW - 28.0f * s, itemH)});
                    }
                }

                // Left Bottom: Kısayollar
                {
                    REAL ky = rowY + profH + gap;
                    ui::GlassCard(g, px, ky, leftW, keysH, 10.0f * s);
                    ui::Text(g, T(L"K\u0131sayollar"), cHeadF, px + 22.0f * s, ky + 14.0f * s, textBr);
                    struct KC { const wchar_t* key; const wchar_t* lbl; };
                    const KC kcs[6] = {
                        {L"F10", L"Grafik"}, {L"F3", L"Modlar"}, {L"F4", L"Men\u00FC"},
                        {L"T", L"Telsiz"}, {L"Y", L"Tablet"}, {L"Home", L"M\u00FCzik"}
                    };
                    REAL kx = px + 22.0f * s;
                    REAL kMid = ky + keysH * 0.62f;
                    REAL kGap = 14.0f * s;
                    for (int i = 0; i < 6; ++i) {
                        REAL kw = ui::TextW(g, kcs[i].key, linkF) + 14.0f * s;
                        REAL lw = ui::TextW(g, T(kcs[i].lbl), rowSubF) + 6.0f * s;
                        if (kx + kw + lw > px + leftW - 18.0f * s) break;
                        REAL drawn = ui::Keycap(g, kcs[i].key, kx, kMid, s);
                        kx += drawn + 6.0f * s;
                        ui::Text(g, T(kcs[i].lbl), rowSubF, kx, kMid - rowSubF.GetHeight(&g) * 0.5f - 0.5f, subBr);
                        kx += ui::TextW(g, T(kcs[i].lbl), rowSubF) + kGap;
                    }
                }

                // Right Column: Single Clean Sistem & Kurulum card
                {
                    ui::GlassCard(g, rx, rowY, rightW, rowH, 10.0f * s);
                    ui::Text(g, T(L"Sistem & Kurulum"), cHeadF, rx + 22.0f * s, rowY + 16.0f * s, textBr);
                    REAL uW = ui::TextW(g, T(L"G\u00FCncelle"), linkF) + 10.0f * s;
                    g.DrawString(T(L"G\u00FCncelle"), -1, &linkF,
                                 RectF(rx + rightW - 22.0f * s - uW, rowY + 14.0f * s, uW, 24.0f * s), &sfRightMid, &goldBr);
                    g_hitZones.push_back({HIT_BTN_UPDATE, RectF(rx + rightW - 22.0f * s - uW, rowY + 12.0f * s, uW, 28.0f * s)});

                    kzsf::Safe sfP = kzsf::Profile(kz::S.hw);
                    kz::Row* prP = kz::FindRow(kz::R_PRESET);
                    int tP = (prP && prP->sel >= 0 && prP->sel < 4) ? prP->sel : (kz::S.hw.bottleneckClass == 0 ? 0 : 2);
                    int estMB = kzsc::EstimateVramMB(tP, kz::SelVal(kz::R_RES), kz::SelVal(kz::R_TEXDETAIL), kz::SelVal(kz::R_FG), sfP.rtLow);
                    unsigned long long totMB = kz::S.hw.vramMB > 0 ? kz::S.hw.vramMB : 8192ull;
                    double rat = std::min(1.0, static_cast<double>(estMB) / static_cast<double>(totMB));

                    Font bigV(&df, 18.0f * s, FontStyleBold, UnitPoint);
                    wchar_t vStr[64]{}; swprintf(vStr, 64, L"%.1f / %.1f GB", estMB / 1024.0, totMB / 1024.0);
                    ui::Text(g, vStr, bigV, rx + 22.0f * s, rowY + 50.0f * s, textBr);
                    g.DrawString(T(L"Tahmini VRAM"), -1, &rowSubF,
                                 RectF(rx + 22.0f * s, rowY + 54.0f * s, rightW - 44.0f * s, 20.0f * s), &sfRightMid, &dimBr);

                    REAL barW = rightW - 44.0f * s;
                    SolidBrush trk(Color(255, 32, 36, 46));
                    ui::FillRound(g, rx + 22.0f * s, rowY + 86.0f * s, barW, 4.0f * s, 2.0f * s, trk);
                    SolidBrush fillB((rat > 0.92) ? ui::kRed : (rat > 0.78) ? ui::kGold : ui::kGreen);
                    ui::FillRound(g, rx + 22.0f * s, rowY + 86.0f * s, std::max(8.0f * s, static_cast<REAL>(barW * rat)), 4.0f * s, 2.0f * s, fillB);

                    // Clean key-value rows
                    kzsc::SimResult simP = kzsc::SimulateCurrent(kz::S.hw, tP, kz::SelVal(kz::R_RES), kz::SelVal(kz::R_UPMODE),
                                                                 kz::SelVal(kz::R_TEXDETAIL), atoi(kz::SelVal(kz::R_FPS).c_str()),
                                                                 kz::SelVal(kz::R_FG), sfP.rtLow);
                    std::string smVal = kz::SelVal(kz::R_SIMPLE_MODE);
                    std::wstring perfVal = std::wstring((smVal == "akicilik") ? L"Ak\u0131c\u0131l\u0131k" : (smVal == "kalite") ? L"Kalite" : L"Otomatik")
                                         + L" \u2022 ~" + std::to_wstring(simP.estOutFps) + L" FPS";
                    bool vehOn = (kz::ReadModToggleIni(g_baseDir, L"vehicles", 0) == 1);
                    bool polOn = kz::Exists(g_baseDir + L"\\mods\\Florinida FR.dll") && (kz::ReadModToggleIni(g_baseDir, L"police", 1) != 0);
                    const wchar_t* vehTxt = vehOn ? L"8 Modlu Ara\u00E7" : (polOn ? L"Polis & Taksi" : L"Vanilya");

                    struct KV { const wchar_t* k; const wchar_t* v; Color col; int hitId; };
                    const KV kvs[4] = {
                        {L"Performans", perfVal.c_str(), ui::Theme().bright, HIT_HOME_TOGGLE_PERF},
                        {L"Polis Modu", polOn ? L"A\u00E7\u0131k" : L"Kapal\u0131", polOn ? ui::kGreen : ui::kSub, HIT_HOME_TOGGLE_POLICE},
                        {L"Ara\u00E7 Paketi", vehTxt, ui::kText, HIT_HOME_TOGGLE_VEHICLES},
                        {L"T\u00FCrk\u00E7e Dublaj", L"Aktif", ui::kGreen, HIT_NONE}
                    };
                    REAL ky = rowY + 106.0f * s, krH = 34.0f * s;
                    for (int i = 0; i < 4; ++i) {
                        if (ky + krH > rowY + rowH - 86.0f * s) break;
                        if (i > 0) {
                            SolidBrush ln(Color(255, 30, 34, 44));
                            g.FillRectangle(&ln, rx + 22.0f * s, ky, rightW - 44.0f * s, 1.0f);
                        }
                        if (kvs[i].hitId != HIT_NONE) {
                            float rhv = g_animUi.GetHover(kvs[i].hitId);
                            if (rhv > 0.04f) {
                                SolidBrush hBg(Color(static_cast<BYTE>(180 * rhv), 32, 37, 49));
                                ui::FillRound(g, rx + 14.0f * s, ky + 2.0f * s, rightW - 28.0f * s, krH - 4.0f * s, 6.0f * s, hBg);
                            }
                            g_hitZones.push_back({kvs[i].hitId, RectF(rx + 14.0f * s, ky + 2.0f * s, rightW - 28.0f * s, krH - 4.0f * s)});
                        }
                        g.DrawString(T(kvs[i].k), -1, &rowSubF, RectF(rx + 22.0f * s, ky, rightW * 0.55f, krH), &sfLeftMid, &subBr);
                        SolidBrush vb(kvs[i].col);
                        g.DrawString(T(kvs[i].v), -1, &rowNameF, RectF(rx + rightW * 0.40f, ky, rightW * 0.60f - 22.0f * s, krH), &sfRightMid, &vb);
                        ky += krH;
                    }

                    // Bottom 2-button action row + quiet folder links
                    REAL bH = 36.0f * s, bW = (rightW - 52.0f * s) * 0.5f, bY = rowY + rowH - 72.0f * s;
                    ui::GhostBtn(g, HIT_BTN_PROFILE_MODE, rx + 22.0f * s, bY, bW, bH, T(L"Grafik Ayarlar\u0131"), s);
                    ui::GhostBtn(g, HIT_HOME_OPEN_MODS, rx + 30.0f * s + bW, bY, bW, bH, T(L"Modlar"), s);

                    REAL fY = rowY + rowH - 28.0f * s;
                    std::wstring f1 = T(L"Kay\u0131t Klas\u00F6r\u00FC");
                    std::wstring f2 = T(L"Oyun Klas\u00F6r\u00FC");
                    REAL w1 = ui::TextW(g, f1, rowSubF);
                    REAL w2 = ui::TextW(g, f2, rowSubF);
                    REAL fx = rx + (rightW - (w1 + w2 + 22.0f * s)) * 0.5f;
                    ui::Text(g, f1, rowSubF, fx, fY, dimBr);
                    g_hitZones.push_back({HIT_BTN_SAVES_DIR, RectF(fx - 4.0f * s, fY - 2.0f * s, w1 + 8.0f * s, 20.0f * s)});
                    ui::Text(g, L"\u00B7", rowSubF, fx + w1 + 9.0f * s, fY, dimBr);
                    ui::Text(g, f2, rowSubF, fx + w1 + 22.0f * s, fY, dimBr);
                    g_hitZones.push_back({HIT_HOME_OPEN_GAME_DIR, RectF(fx + w1 + 18.0f * s, fY - 2.0f * s, w2 + 8.0f * s, 20.0f * s)});
                }
            }

            // ================= MODALS =================
            Font modTitleF(&df, 14.5f * s, FontStyleBold, UnitPoint);
            Font bodyF(&bf, std::max(9.6f, 10.0f * s), FontStyleRegular, UnitPoint);
            SolidBrush bodyBr(ui::kSub);
            auto dimAll = [&]() {
                SolidBrush dim(Color(168, 6, 7, 10));
                g.FillRectangle(&dim, 0.0f, 0.0f, sw, sh);
                g_hitZones.clear();
            };
            if (g_uiState == UI_NEW_NAME || g_uiState == UI_CONFIRM_DEL) {
                dimAll();
                bool isNew = g_uiState == UI_NEW_NAME;
                bool show100 = isNew && Has100();
                REAL mw = 560.0f * s, mh = (isNew ? (show100 ? 346.0f : 272.0f) : 226.0f) * s, mx = (sw - mw) * 0.5f, my = (sh - mh) * 0.5f;
                ui::Panel(g, mx, my, mw, mh, s);
                REAL ix = mx + 32.0f * s, iw = mw - 64.0f * s;
                if (isNew) {
                    ui::Text(g, T(L"Yeni Hik\u00E2ye Olu\u015Ftur"), modTitleF, ix, my + 28.0f * s, textBr);
                    REAL iy = my + 104.0f * s, ih = 46.0f * s;
                    if (show100) {
                        REAL segY = my + 72.0f * s, segH = 38.0f * s, segW = (iw - 10.0f * s) * 0.5f;
                        const int ids[2] = {HIT_NEW_FRESH, HIT_NEW_100};
                        const wchar_t* labs[2] = {L"S\u0131f\u0131rdan Ba\u015Fla", L"%100 Hik\u00E2ye"};
                        Font segF(&bf, 9.4f * s, FontStyleBold, UnitPoint);
                        for (int k = 0; k < 2; ++k) {
                            REAL sx = ix + k * (segW + 10.0f * s);
                            bool on = (k == 1) == g_newFrom100, hv = g_hoverId == ids[k];
                            if (on) {
                                const ui::AccentTheme& th = ui::Theme();
                                SolidBrush sb(th.top);
                                Pen sp(th.rim, 1.0f);
                                ui::FillRound(g, sx, segY, segW, segH, 7.0f * s, sb);
                                ui::StrokeRound(g, sx, segY, segW, segH, 7.0f * s, sp);
                                SolidBrush dt(Color(255, 255, 255, 255));
                                g.DrawString(T(labs[k]), -1, &segF, RectF(sx, segY, segW, segH), &sfCenter, &dt);
                            } else {
                                SolidBrush sb(hv ? ui::kSurfaceHi : ui::kSurface);
                                Pen sp(ui::kBorder, 1.0f);
                                ui::FillRound(g, sx, segY, segW, segH, 7.0f * s, sb);
                                ui::StrokeRound(g, sx, segY, segW, segH, 7.0f * s, sp);
                                g.DrawString(T(labs[k]), -1, &segF, RectF(sx, segY, segW, segH), &sfCenter, &subBr);
                            }
                            g_hitZones.push_back({ids[k], RectF(sx, segY, segW, segH)});
                        }
                        iy = my + 168.0f * s;
                    }
                    ui::Text(g, g_newFrom100 && show100 ? T(L"Profil ad\u0131 yaz (%100 tamamlanm\u0131\u015F hik\u00E2yeyle ba\u015Flar):")
                                                        : T(L"Profil ad\u0131 yaz (s\u0131" L"f\u0131rdan 1. g\u00F6rev ile ba\u015Flar):"),
                             bodyF, ix, iy - 28.0f * s, bodyBr);
                    SolidBrush inBr(Color(255, 11, 12, 15));
                    Pen inPen(ui::kGold, 1.2f);
                    ui::FillRound(g, ix, iy, iw, ih, 7.0f * s, inBr);
                    ui::StrokeRound(g, ix, iy, iw, ih, 7.0f * s, inPen);
                    Font inF(&bf, 12.0f * s, FontStyleRegular, UnitPoint);
                    if (g_newNameBuf.empty()) {
                        const wchar_t* phTxt = (g_newFrom100 && show100) ? T(L"Y\u00FCzde 100 Hik\u00E2ye") : T(L"\u00D6rn: Benim Hik\u00E2yem...");
                        g.DrawString(phTxt, -1, &inF, RectF(ix + 14.0f * s, iy, iw - 28.0f * s, ih), &sfLeftMid, &dimBr);
                    }
                    bool caretOn = ((GetTickCount64() / 450) % 2) == 0;
                    std::wstring disp = g_newNameBuf + (caretOn ? L"|" : L"");
                    g.DrawString(disp.c_str(), -1, &inF, RectF(ix + 14.0f * s, iy, iw - 28.0f * s, ih), &sfLeftMid, &textBr);
                    REAL by = my + mh - 68.0f * s, bh = 40.0f * s;
                    ui::GhostBtn(g, HIT_BTN_MODAL_CANCEL, ix, by, 140.0f * s, bh, T(L"\u0130ptal"), s);
                    ui::PrimaryBtn(g, HIT_BTN_MODAL_OK, mx + mw - 232.0f * s, by, 200.0f * s, bh, T(L"Olu\u015Ftur & Ba\u015Flat"), s);
                } else {
                    ui::Text(g, T(L"Profili Sil"), modTitleF, ix, my + 28.0f * s, textBr);
                    std::wstring target = (g_selectedIdx >= 0 && g_selectedIdx < static_cast<int>(g_profiles.size())) ? g_profiles[g_selectedIdx].name : L"";
                    std::wstring msg = T(L"\"%ls\" profili kal\u0131c\u0131 olarak silinecek.");
                    size_t pos = msg.find(L"%ls");
                    if (pos != std::wstring::npos) msg.replace(pos, 3, target);
                    ui::Text(g, ui::Ellipsize(g, msg, bodyF, iw), bodyF, ix, my + 78.0f * s, bodyBr);
                    REAL by = my + mh - 68.0f * s, bh = 40.0f * s;
                    ui::GhostBtn(g, HIT_BTN_MODAL_CANCEL, ix, by, 140.0f * s, bh, T(L"Vazge\u00E7"), s);
                    ui::DangerBtn(g, HIT_BTN_MODAL_OK, mx + mw - 172.0f * s, by, 140.0f * s, bh, T(L"Sil"), s);
                }
            } else if (g_uiState == UI_PRELAUNCH_WARN) {
                dimAll();
                REAL mw = 600.0f * s, mh = 286.0f * s, mx = (sw - mw) * 0.5f, my = (sh - mh) * 0.5f;
                ui::Panel(g, mx, my, mw, mh, s);
                REAL ix = mx + 32.0f * s, iw = mw - 64.0f * s;
                ui::Text(g, T(L"D\u00FC\u015F\u00FCk Sanal Bellek Uyar\u0131s\u0131"), modTitleF, ix, my + 28.0f * s, goldBr);
                wchar_t msg[320]{};
                swprintf(msg, 320, T(L"Sistemin toplam sanal belle\u011Fi (Commit) %.1f GB. GTA VI'n\u0131n y\u00FCklenirken kapanmamas\u0131 i\u00E7in en az 36 GB \u00F6nerilir."), g_prelaunchCommitGB);
                g.DrawString(msg, -1, &bodyF, RectF(ix, my + 76.0f * s, iw, 92.0f * s), nullptr, &bodyBr);
                if (g_prelaunchFixing) {
                    ui::Text(g, T(L"Sanal bellek (pagefile) ayarlan\u0131yor, l\u00FCtfen bekle..."), bodyF, ix, my + 172.0f * s, goldBr);
                } else {
                    REAL by = my + mh - 66.0f * s, bh = 40.0f * s;
                    ui::GhostBtn(g, HIT_PRELAUNCH_SKIP, ix, by, 180.0f * s, bh, T(L"Yine de Ba\u015Flat"), s);
                    ui::PrimaryBtn(g, HIT_PRELAUNCH_FIX, mx + mw - 262.0f * s, by, 230.0f * s, bh, T(L"Otomatik D\u00FCzelt (36 GB)"), s);
                }
            } else if (g_uiState == UI_IMPORT) {
                dimAll();
                REAL mw = 600.0f * s, mh = 264.0f * s, mx = (sw - mw) * 0.5f, my = (sh - mh) * 0.5f;
                ui::Panel(g, mx, my, mw, mh, s);
                REAL lx = mx + 32.0f * s, lw = mw - 64.0f * s;
                ui::Text(g, T(L"%100 Hik\u00E2ye Paketi"), modTitleF, lx, my + 28.0f * s, textBr);
                bool has100 = Has100();
                int idx100 = Find100ProfileIdx();
                Font rowT(&df, 11.4f * s, FontStyleBold, UnitPoint);
                Font rowS(&bf, std::max(8.6f, 9.0f * s), FontStyleRegular, UnitPoint);
                REAL ry = my + 76.0f * s, rowH = 84.0f * s;
                ui::GlassCard(g, lx, ry, lw, rowH, 8.0f * s);
                ui::Text(g, T(L"Y\u00FCzde 100 Hik\u00E2ye"), rowT, lx + 18.0f * s, ry + 18.0f * s, textBr);
                std::wstring stLine = (idx100 >= 0) ? (T(L"\u2714 Y\u00FCkl\u00FC: ") + g_profiles[idx100].name)
                                    : (has100 ? T(L"Haz\u0131r paket mevcut  \u2022  Tek t\u0131kla eklenir")
                                              : T(L"Haz\u0131r %100 paketi bulunamad\u0131"));
                ui::Text(g, ui::Ellipsize(g, stLine, rowS, lw - 200.0f * s), rowS, lx + 18.0f * s, ry + 46.0f * s, subBr);
                REAL bw = 148.0f * s, bh = 38.0f * s, bx = lx + lw - bw - 16.0f * s, bby = ry + (rowH - bh) * 0.5f;
                if (idx100 >= 0 && g_profiles.size() > 1) ui::DangerBtn(g, HIT_IMP_PICK, bx, bby, bw, bh, T(L"Kald\u0131r"), s);
                else if (idx100 < 0 && has100) ui::PrimaryBtn(g, HIT_IMP_ALL, bx, bby, bw, bh, T(L"Y\u00FCkle"), s);
                ui::GhostBtn(g, HIT_IMP_CLOSE, lx + lw - 136.0f * s, my + mh - 64.0f * s, 136.0f * s, 38.0f * s, T(L"Kapat"), s);
            }

            ui::Toast(g, sw, s);

            // Language Popover anchored above bottom-left lang pill
            if (g_langOpen) {
                REAL rowH = 34.0f * s, lw = 200.0f * s;
                REAL lx = 12.0f * s, lh = rowH * kzl::L__COUNT + 38.0f * s;
                REAL ly = footY - lh - 6.0f * s;
                ui::Panel(g, lx, ly, lw, lh, s);
                g_hitZones.push_back({HIT_LANG_BASE + 99, RectF(lx, ly, lw, lh)});
                Font capF(&bf, std::max(7.4f, 7.6f * s), FontStyleBold, UnitPoint);
                ui::Text(g, ui::Upper(T(L"D\u0130L")) + L" / LANGUAGE", capF, lx + 14.0f * s, ly + 12.0f * s, dimBr);
                FontFamily zf(L"Microsoft YaHei UI");
                Font rowF(&bf, 9.6f * s, FontStyleRegular, UnitPoint);
                Font rowBold(&bf, 9.6f * s, FontStyleBold, UnitPoint);
                Font zF(&zf, 9.6f * s, FontStyleRegular, UnitPoint);
                for (int i = 0; i < kzl::L__COUNT; ++i) {
                    REAL ryy = ly + 32.0f * s + rowH * i;
                    bool cur = (i == kzl::g_lang), hov = (g_hoverId == HIT_LANG_BASE + i);
                    if (cur) {
                        SolidBrush rb(Color(255, 32, 36, 46));
                        ui::FillRound(g, lx + 6.0f * s, ryy + 2.0f * s, lw - 12.0f * s, rowH - 4.0f * s, 6.0f * s, rb);
                    } else if (hov) {
                        SolidBrush rb(Color(255, 26, 29, 37));
                        ui::FillRound(g, lx + 6.0f * s, ryy + 2.0f * s, lw - 12.0f * s, rowH - 4.0f * s, 6.0f * s, rb);
                    }
                    g_hitZones.push_back({HIT_LANG_BASE + i, RectF(lx + 6.0f * s, ryy, lw - 12.0f * s, rowH)});
                    const Font& nf = (i == kzl::L_ZH) ? zF : (cur ? rowBold : rowF);
                    g.DrawString(kzl::kNames[i], -1, &nf, RectF(lx + 14.0f * s, ryy, lw - 46.0f * s, rowH), &sfLeftMid, cur ? &textBr : &subBr);
                    if (cur) {
                        Pen ck(ui::kGold, 1.8f * s);
                        ui::CheckIcon(g, lx + lw - 22.0f * s, ryy + rowH * 0.5f, 4.6f * s, ck);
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
                kzfx::DrawIntroSplash(g, g_introImg, sw, sh, s, it, T(L"Atlamak i\u00E7in t\u0131kla"));
            }
        }
    }

    BitBlt(hdcWin, 0, 0, g_scrW, g_scrH, g_backDc, 0, 0, SRCCOPY);
}
