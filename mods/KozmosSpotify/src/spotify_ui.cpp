#include "spotify_ui.h"

#include "../../KozmosMenu/sdk/vicehook/inc/main.h"
#include <shellapi.h>
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <random>

namespace kzmusic {

namespace {

// Kozmos paleti (0xRRGGBBAA): pembe vurgu #FF3CAC, camgobegi #00F5D4
constexpr uint32_t C_BG_DIM     = 0x0507099E;
constexpr uint32_t C_WIN_BG     = 0x120E1CF4;
constexpr uint32_t C_SIDE_BG    = 0x0B0814F8;
constexpr uint32_t C_BAR_BG     = 0x161222F8;
constexpr uint32_t C_CARD       = 0x1C1628F5;
constexpr uint32_t C_CARD_HOV   = 0x2A2238FA;
constexpr uint32_t C_ROW_HOV    = 0x251E33F2;
constexpr uint32_t C_ROW_PLAY   = 0x2A1430F2;
constexpr uint32_t C_NAV_ACT    = 0x2E1636F5;
constexpr uint32_t C_BTN_GRN_D  = 0x3A1642F5;
constexpr uint32_t C_BTN_AMB_D  = 0x3D2B14F5;
constexpr uint32_t C_GREEN      = 0xFF3CACFF;
constexpr uint32_t C_GREEN_HI   = 0xFF6EC7FF;
constexpr uint32_t C_WHITE      = 0xF5F7FAFF;
constexpr uint32_t C_TEXT_DIM   = 0xA8B0BCFF;
constexpr uint32_t C_TEXT_MUTE  = 0x6D7582FF;
constexpr uint32_t C_AMBER      = 0xFFB84DFF;
constexpr uint32_t C_RED        = 0xF25C66FF;
constexpr uint32_t C_BORDER     = 0x2C2440FF;
constexpr uint32_t C_MODAL_BG   = 0x181B20FC;

// Global thread-safe mouse state bridged from WH_MOUSE_LL
std::atomic<bool> g_hookUiOpen{false};
std::atomic<bool> g_hookWheelActive{false};
std::atomic<bool> g_hookPhoneActive{false};
std::atomic<float> g_phoneHitX{0.858f};
std::atomic<float> g_phoneHitY{0.778f};
std::atomic<float> g_phoneHitHalfW{0.022f};
std::atomic<float> g_phoneHitHalfH{0.036f};

static uint32_t MulAlpha(uint32_t rgba, float a) {
    a = std::clamp(a, 0.0f, 1.0f);
    uint32_t origA = rgba & 0xFFu;
    uint32_t newA = static_cast<uint32_t>(float(origA) * a + 0.5f);
    if (newA > 255u) newA = 255u;
    return (rgba & 0xFFFFFF00u) | newA;
}

std::atomic<int> g_rawWheelDelta{0};
std::atomic<bool> g_rawLeftDown{false};
std::atomic<bool> g_rawLeftClick{false};
std::atomic<bool> g_rawRightClick{false};
std::atomic<LONG> g_rawMouseX{0};
std::atomic<LONG> g_rawMouseY{0};

HHOOK g_mouseHook = nullptr;
HANDLE g_hookThread = nullptr;
DWORD g_hookThreadId = 0;

static HWND FindGameWindow() {
    HWND fg = GetForegroundWindow();
    if (!fg) return nullptr;
    DWORD pid = 0;
    GetWindowThreadProcessId(fg, &pid);
    if (pid == GetCurrentProcessId()) return fg;
    return nullptr;
}

static LRESULT CALLBACK LowLevelMouseProc(int code, WPARAM wParam, LPARAM lParam) {
    if (code == HC_ACTION && GameInViewSafe()) {
        const auto* ms = reinterpret_cast<const MSLLHOOKSTRUCT*>(lParam);
        g_rawMouseX.store(ms->pt.x, std::memory_order_relaxed);
        g_rawMouseY.store(ms->pt.y, std::memory_order_relaxed);

        if (wParam == WM_LBUTTONDOWN) {
            g_rawLeftDown.store(true, std::memory_order_relaxed);
            g_rawLeftClick.store(true, std::memory_order_relaxed);
            if (g_hookUiOpen.load(std::memory_order_relaxed)) return 1;
            if (g_hookPhoneActive.load(std::memory_order_relaxed)) {
                HWND hw = FindGameWindow();
                if (hw) {
                    POINT pt = ms->pt;
                    ScreenToClient(hw, &pt);
                    RECT rc{};
                    GetClientRect(hw, &rc);
                    if (rc.right > 0 && rc.bottom > 0) {
                        float nx = float(pt.x) / float(rc.right);
                        float ny = float(pt.y) / float(rc.bottom);
                        float hx = g_phoneHitX.load(std::memory_order_relaxed);
                        float hy = g_phoneHitY.load(std::memory_order_relaxed);
                        float hwBox = g_phoneHitHalfW.load(std::memory_order_relaxed);
                        float hhBox = g_phoneHitHalfH.load(std::memory_order_relaxed);
                        if (fabsf(nx - hx) < hwBox && fabsf(ny - hy) < hhBox) {
                            return 1;
                        }
                    }
                }
            }
        } else if (wParam == WM_LBUTTONUP) {
            g_rawLeftDown.store(false, std::memory_order_relaxed);
            if (g_hookUiOpen.load(std::memory_order_relaxed)) return 1;
        } else if (wParam == WM_RBUTTONDOWN) {
            g_rawRightClick.store(true, std::memory_order_relaxed);
            if (g_hookUiOpen.load(std::memory_order_relaxed)) return 1;
        } else if (wParam == WM_RBUTTONUP) {
            if (g_hookUiOpen.load(std::memory_order_relaxed)) return 1;
        } else if (wParam == WM_MOUSEWHEEL) {
            short d = static_cast<short>(HIWORD(ms->mouseData));
            g_rawWheelDelta.fetch_add(d, std::memory_order_relaxed);
            if (g_hookUiOpen.load(std::memory_order_relaxed) || g_hookWheelActive.load(std::memory_order_relaxed)) {
                return 1;
            }
        }
    }
    return CallNextHookEx(g_mouseHook, code, wParam, lParam);
}

static DWORD WINAPI MouseHookThreadProc(LPVOID) {
    g_mouseHook = SetWindowsHookExW(WH_MOUSE_LL, LowLevelMouseProc, nullptr, 0);
    MSG msg{};
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    if (g_mouseHook) {
        UnhookWindowsHookEx(g_mouseHook);
        g_mouseHook = nullptr;
    }
    return 0;
}

static bool Hit(float mx, float my, float x, float y, float w, float h) {
    return mx >= x && mx <= (x + w) && my >= y && my <= (y + h);
}

static std::string FmtSec(int sec) {
    if (sec < 0) sec = 0;
    int m = sec / 60;
    int s = sec % 60;
    char buf[32];
    snprintf(buf, sizeof(buf), "%d:%02d", m, s);
    return buf;
}

static std::string TruncUtf8(const std::string& s, size_t maxChars) {
    if (s.empty() || maxChars < 4) return s;
    std::string out;
    size_t count = 0;
    for (size_t i = 0; i < s.size();) {
        unsigned char c = static_cast<unsigned char>(s[i]);
        size_t clen = (c < 0x80) ? 1 : ((c & 0xE0) == 0xC0) ? 2 : ((c & 0xF0) == 0xE0) ? 3 : 4;
        if (i + clen > s.size()) break;
        if (count + 3 >= maxChars && i + clen < s.size()) {
            out += "...";
            return out;
        }
        out.append(s, i, clen);
        i += clen;
        count++;
    }
    return out;
}

static void PopBackUtf8(std::string& s) {
    while (!s.empty()) {
        unsigned char b = static_cast<unsigned char>(s.back());
        s.pop_back();
        if ((b & 0xC0) != 0x80) break;
    }
}

static std::mt19937& Rng() {
    static std::mt19937 gen(static_cast<unsigned>(GetTickCount64()));
    return gen;
}

}  // namespace

void SpotifyUI::Initialize(const std::wstring& modRootDir, UserData* data, AudioEngine* audio, GameBridge* bridge, const UiConfig& cfg) {
    m_modRoot = modRootDir;
    m_data = data;
    m_audio = audio;
    m_bridge = bridge;
    m_cfg = cfg;
    g_phoneHitX.store(0.5640f, std::memory_order_relaxed);
    g_phoneHitY.store(0.6099f, std::memory_order_relaxed);
    g_phoneHitHalfW.store(0.020f * cfg.phoneIconScale, std::memory_order_relaxed);
    g_phoneHitHalfH.store(0.034f * cfg.phoneIconScale, std::memory_order_relaxed);

    if (m_data && m_audio) {
        m_audio->SetVolume(m_data->Prefs().volume);
        m_audio->SetMuted(m_data->Prefs().muted);
        if (!m_data->Prefs().lastTrackKey.empty()) {
            m_currentTrackIdx = m_data->FindTrackIndexByKey(m_data->Prefs().lastTrackKey);
        }
        if (m_currentTrackIdx < 0 && !m_data->Tracks().empty()) {
            m_currentTrackIdx = 0;
        }
    }
    InstallMouseHook();
}

void SpotifyUI::Shutdown() {
    SetOpen(false);
    UninstallMouseHook();
}

void SpotifyUI::InstallMouseHook() {
    if (g_hookThread) return;
    g_hookThread = CreateThread(nullptr, 0, MouseHookThreadProc, nullptr, 0, &g_hookThreadId);
}

void SpotifyUI::UninstallMouseHook() {
    if (g_hookThread) {
        PostThreadMessageW(g_hookThreadId, WM_QUIT, 0, 0);
        WaitForSingleObject(g_hookThread, 1500);
        CloseHandle(g_hookThread);
        g_hookThread = nullptr;
        g_hookThreadId = 0;
    }
}

const char* SpotifyUI::Tr(const char* trStr, const char* enStr) const {
    return (m_cfg.lang == "en") ? enStr : trStr;
}

void SpotifyUI::SetOpen(bool open) {
    if (m_open == open) return;
    m_open = open;
    g_hookUiOpen.store(open, std::memory_order_relaxed);
    if (open) {
        m_phoneHintShownOnce = true;
        m_phoneHintEndMs = 0;
    } else {
        m_modal = Modal::None;
        m_searchActive = false;
        m_draggingSeek = false;
        m_draggingVol = false;
    }
}

void SpotifyUI::ToggleOpen() {
    SetOpen(!m_open);
}

void SpotifyUI::LoadTextures() {
    if (m_texLoaded) return;
    m_texLoaded = true;
    auto ld = [&](const char* rel) -> int {
        std::string full = WideToUtf8(m_modRoot) + "\\" + rel;
        return createTexture(full.c_str());
    };
    m_txLogo          = ld("ui\\kozmos_muzik.png");
    m_txLogoGlow      = ld("ui\\kozmos_muzik_glow.png");
    m_txPhoneApp      = ld("ui\\kozmos_muzik.png");
    m_txPhoneAppFocus = ld("ui\\kozmos_muzik_glow.png");
    m_txPanel         = ld("ui\\panel_bg.png");
    m_txCard     = ld("ui\\card_bg.png");
    m_txCardHov  = ld("ui\\card_hover.png");
    m_txPillG    = ld("ui\\pill_green.png");
    m_txPillD    = ld("ui\\pill_dark.png");
    m_txPlay     = ld("ui\\ic_play.png");
    m_txPlayW    = ld("ui\\ic_play_w.png");
    m_txPause    = ld("ui\\ic_pause.png");
    m_txPrev     = ld("ui\\ic_prev.png");
    m_txNext     = ld("ui\\ic_next.png");
    m_txBack10   = ld("ui\\ic_back10.png");
    m_txFwd10    = ld("ui\\ic_fwd10.png");
    m_txShuf     = ld("ui\\ic_shuffle.png");
    m_txShufOn   = ld("ui\\ic_shuffle_on.png");
    m_txRep      = ld("ui\\ic_repeat.png");
    m_txRepOn    = ld("ui\\ic_repeat_on.png");
    m_txRep1     = ld("ui\\ic_repeat_one.png");
    m_txHeart    = ld("ui\\ic_heart.png");
    m_txHeartOn  = ld("ui\\ic_heart_on.png");
    m_txPlus     = ld("ui\\ic_plus.png");
    m_txTrash    = ld("ui\\ic_trash.png");
    m_txSearch   = ld("ui\\ic_search.png");
    m_txHome     = ld("ui\\ic_home.png");
    m_txAlbum    = ld("ui\\ic_album.png");
    m_txArtist   = ld("ui\\ic_artist.png");
    m_txMusic    = ld("ui\\ic_music.png");
    m_txPlaylist = ld("ui\\ic_playlist.png");
    m_txCar      = ld("ui\\ic_car.png");
    m_txHp       = ld("ui\\ic_headphones.png");
    m_txHpOff    = ld("ui\\ic_headphones_off.png");
    m_txVol      = ld("ui\\ic_vol_high.png");
    m_txMute     = ld("ui\\ic_vol_mute.png");
    m_txCursor   = ld("ui\\ic_cursor.png");
}

int SpotifyUI::GetArtTex(const std::string& stationId) {
    auto it = m_artTex.find(stationId);
    if (it != m_artTex.end()) return it->second;
    std::string p = WideToUtf8(m_modRoot) + "\\art\\" + stationId + ".png";
    int t = createTexture(p.c_str());
    if (t < 0 && stationId != "art_playlist") {
        std::string fb = WideToUtf8(m_modRoot) + "\\art\\art_playlist.png";
        t = createTexture(fb.c_str());
    }
    m_artTex[stationId] = t;
    return t;
}

void SpotifyUI::TriggerMiniToast(const char* actionTr, const char* actionEn,
                                 const std::string& customTitle, const std::string& customSub) {
    ULONGLONG now = GetTickCount64();
    m_toastVisible = true;
    m_toastStartMs = now;
    m_toastHoldUntilMs = now + 3200;
    m_toastAction = Tr(actionTr, actionEn);
    m_toastCustomTitle = customTitle;
    m_toastCustomSub = customSub;
}

void SpotifyUI::ComputePhoneSlotRect(const GameState& /*st*/, float& cx, float& cy, float& szW, float& szH) const {
    // Telefon acikken ekranin sag tarafinda sabit "Kozmos Muzik" karti. Oyundaki telefon 3B bir
    // nesne ve elde hareket ediyor; ekrana sabit koordinatla cizilen bir ikon onun uzerine hic
    // oturmuyordu. config.ini: phone_x / phone_y (0.25-0.95) kartin merkezini elle tasir.
    cx = (m_cfg.phoneIconX > 0.25f) ? m_cfg.phoneIconX : 0.865f;
    cy = (m_cfg.phoneIconY > 0.25f) ? m_cfg.phoneIconY : 0.50f;
    szW = 0.170f * m_cfg.phoneIconScale;
    szH = 0.064f * m_cfg.phoneIconScale;
}

void SpotifyUI::OnKeyEvent(DWORD key, BYTE scanCode, BOOL wasDown, BOOL isUp) {
    if (isUp) return;

    // Kisayol (Home): olay ile gelirse de ac/kapa; ayni basis ayrica yoklama ile de yakalanir (cift tetik engellenir)
    if (!wasDown && int(key) == m_cfg.hotkeyVK) {
        HotkeyPressed();
        return;
    }

    // Media keys work globally even when overlay closed
    if (!wasDown) {
        if (key == VK_MEDIA_PLAY_PAUSE && m_audio && m_audio->IsActive()) {
            bool willPause = m_audio->IsPlaying();
            m_audio->TogglePause();
            TriggerMiniToast(willPause ? "Duraklatıldı" : "Devam Ediyor", willPause ? "Paused" : "Resumed");
            return;
        }
        if (key == VK_MEDIA_NEXT_TRACK && !m_queue.empty()) {
            AdvanceTrack(1);
            return;
        }
        if (key == VK_MEDIA_PREV_TRACK && !m_queue.empty()) {
            AdvanceTrack(-1);
            return;
        }
    }

    const GameState& st = m_bridge->State();

    // Phone Home Screen navigation & launch bridge
    if (!m_open && !wasDown && st.phoneOpen && st.phoneOnHomeScreen) {
        int slot = std::clamp(st.phoneAppCount, 0, 15);
        if (st.phoneHomeKnown && st.phoneFocusedIndex >= 0) {
            if (!m_phoneSpotifyFocused) {
                if ((st.phoneFocusedIndex == slot - 1 && (key == VK_RIGHT || key == 'D')) ||
                    (st.phoneFocusedIndex == slot - 4 && (key == VK_DOWN || key == 'S'))) {
                    m_phoneSpotifyFocused = true;
                }
            } else {
                if (key == VK_SPACE || key == VK_RETURN) {
                    m_phoneSpotifyFocused = false;
                    SetOpen(true);
                    return;
                }
                if (key == VK_LEFT || key == 'Q' || key == 'A' ||
                    key == VK_UP || key == 'W' || key == VK_ESCAPE ||
                    key == VK_CONTROL || key == VK_LCONTROL) {
                    m_phoneSpotifyFocused = false;
                }
            }
        }
    }

    if (!m_open) return;

    // Close / cancel
    if (!wasDown && (key == VK_ESCAPE || key == VK_GAMEPAD_B)) {
        if (m_modal != Modal::None) {
            m_modal = Modal::None;
        } else if (m_searchActive) {
            m_searchActive = false;
        } else {
            SetOpen(false);
        }
        return;
    }

    // Text input handling for Modals or Search Bar
    bool typing = (m_modal == Modal::NewPlaylist || m_modal == Modal::RenamePlaylist || m_searchActive);
    if (typing) {
        if (key == VK_BACK) {
            if (m_modal != Modal::None) PopBackUtf8(m_modalInput);
            else { PopBackUtf8(m_searchText); m_scrollY = 0.0f; }
            return;
        }
        if (key == VK_RETURN) {
            if (m_modal == Modal::NewPlaylist) {
                int created = m_data->CreatePlaylist(m_modalInput);
                if (created >= 0 && !m_modalTrackKey.empty()) {
                    m_data->ToggleTrackInPlaylist(created, m_modalTrackKey);
                    m_modalTrackKey.clear();
                } else if (created >= 0) {
                    m_detailPlaylistIdx = created;
                    m_tab = Tab::PlaylistDetail;
                    m_scrollY = 0.0f;
                }
                m_modal = Modal::None;
            } else if (m_modal == Modal::RenamePlaylist) {
                m_data->RenamePlaylist(m_modalTargetPlIdx, m_modalInput);
                m_modal = Modal::None;
            } else {
                m_searchActive = false;
            }
            return;
        }
        BYTE ks[256]{};
        GetKeyboardState(ks);
        wchar_t wbuf[8]{};
        int res = ToUnicode(key, scanCode, ks, wbuf, 7, 0);
        if (res > 0 && wbuf[0] >= 32) {
            std::string ch = WideToUtf8(std::wstring(wbuf, res));
            if (m_modal != Modal::None) {
                if (m_modalInput.size() < 42) m_modalInput += ch;
            } else {
                if (m_searchText.size() < 48) { m_searchText += ch; m_scrollY = 0.0f; }
            }
        }
        return;
    }

    if (!wasDown) {
        if (key == VK_SPACE || key == VK_GAMEPAD_X) {
            if (m_audio->IsActive()) {
                bool willPause = m_audio->IsPlaying();
                m_audio->TogglePause();
                TriggerMiniToast(willPause ? "Duraklatıldı" : "Devam Ediyor", willPause ? "Paused" : "Resumed");
            } else if (m_currentTrackIdx >= 0) {
                TryStartTrack(m_currentTrackIdx);
            }
        } else if (key == VK_LEFT || key == VK_GAMEPAD_DPAD_LEFT) {
            m_audio->SeekDelta(-10.0);
            TriggerMiniToast("Geri Sarıldı (-10sn)", "Seek Back (-10s)");
        } else if (key == VK_RIGHT || key == VK_GAMEPAD_DPAD_RIGHT) {
            m_audio->SeekDelta(+10.0);
            TriggerMiniToast("İleri Sarıldı (+10sn)", "Seek Forward (+10s)");
        } else if (key == VK_PRIOR || key == VK_UP) {
            m_scrollY = (std::max)(0.0f, m_scrollY - 0.14f);
        } else if (key == VK_NEXT || key == VK_DOWN) {
            m_scrollY += 0.14f;
        }
    }
}

bool SpotifyUI::TryStartTrack(int trackIdx) {
    const Track* tr = m_data->GetTrack(trackIdx);
    if (!tr) return false;

    AudioRequest req;
    req.cacheKey = Utf8ToWide(tr->stationId + "__" + tr->awcName + ".opus");
    req.awcRpf = Utf8ToWide(tr->awcRpf);
    req.awcName = Utf8ToWide(tr->awcName);
    req.customPath = tr->customPath;
    req.expectedDurationSec = tr->durationMs / 1000.0;

    AudioRequest nextReq;
    AudioRequest* pNext = nullptr;
    if (!m_queue.empty() && m_queuePos + 1 < int(m_queue.size())) {
        if (const Track* nx = m_data->GetTrack(m_queue[m_queuePos + 1])) {
            nextReq.cacheKey = Utf8ToWide(nx->stationId + "__" + nx->awcName + ".opus");
            nextReq.awcRpf = Utf8ToWide(nx->awcRpf);
            nextReq.awcName = Utf8ToWide(nx->awcName);
            nextReq.customPath = nx->customPath;
            pNext = &nextReq;
        }
    }

    m_currentTrackIdx = trackIdx;
    m_pausedByGamePause = false;
    m_data->AddRecent(tr->key);
    m_audio->Play(req, pNext);
    TriggerMiniToast("Şimdi Çalıyor", "Now Playing");
    return true;
}

void SpotifyUI::PlayTrackByIndex(int trackIdx, const std::vector<int>& queue, int queuePos) {
    m_queue = queue;
    m_queuePos = queuePos;
    TryStartTrack(trackIdx);
}

void SpotifyUI::BuildQueueAndPlay(const std::vector<int>& indices, int posInQueue, bool forceShuffle) {
    if (indices.empty()) return;
    m_queue = indices;
    if (forceShuffle) {
        m_data->Prefs().shuffle = true;
        m_data->SaveState();
    }
    if (m_data->Prefs().shuffle && posInQueue < 0) {
        std::shuffle(m_queue.begin(), m_queue.end(), Rng());
        posInQueue = 0;
    } else if (posInQueue < 0) {
        posInQueue = 0;
    }
    m_queuePos = std::clamp(posInQueue, 0, int(m_queue.size()) - 1);
    TryStartTrack(m_queue[m_queuePos]);
}

void SpotifyUI::AdvanceTrack(int delta) {
    if (m_queue.empty()) return;
    if (m_data->Prefs().repeatMode == 2 && delta > 0) {
        TryStartTrack(m_queue[m_queuePos]);
        return;
    }
    if (delta > 0 && m_data->Prefs().shuffle && m_queue.size() > 1) {
        std::uniform_int_distribution<int> dist(0, int(m_queue.size()) - 1);
        int nextPos = dist(Rng());
        if (nextPos == m_queuePos) nextPos = (m_queuePos + 1) % int(m_queue.size());
        m_queuePos = nextPos;
        TryStartTrack(m_queue[m_queuePos]);
        return;
    }
    int next = m_queuePos + delta;
    if (next < 0) next = (m_data->Prefs().repeatMode == 1) ? (int(m_queue.size()) - 1) : 0;
    else if (next >= int(m_queue.size())) {
        if (m_data->Prefs().repeatMode == 1) next = 0;
        else { m_audio->Stop(); return; }
    }
    m_queuePos = next;
    TryStartTrack(m_queue[m_queuePos]);
}

void SpotifyUI::EnforceListeningRule() {
    const GameState& st = m_bridge->State();
    bool can = st.canListen();

    // Auto-start pending song once headphones are equipped
    if (can && m_pendingPlayAfterHpIdx >= 0) {
        int idx = m_pendingPlayAfterHpIdx;
        m_pendingPlayAfterHpIdx = -1;
        TryStartTrack(idx);
    }

    // Muzik artik kulaklik ya da arac sarti olmadan calar; aractan inince durdurulmaz.
    if (false && m_prevCanListen && !can && m_audio->IsPlaying()) {
        m_audio->Pause();
        m_autoPausedOutOfCar = true;
        TriggerMiniToast("Duraklatıldı", "Paused");
        showNotification(Tr("Araçtan inildi — Müzik duraklatıldı (Kulaklık takın)",
                            "Exited vehicle — Music paused (Put on headphones)"));
    } else if (!m_prevCanListen && can && m_autoPausedOutOfCar && m_cfg.autoResume) {
        m_autoPausedOutOfCar = false;
        if (m_audio->IsPaused()) {
            m_audio->Resume();
            TriggerMiniToast("Devam Ediyor", "Resumed");
            showNotification(Tr("Muzik devam ediyor", "Music resumed"));
        }
    }
    m_prevCanListen = can;

    // Auto pause when ESC / Pause Menu opens; resume automatically on close
    if (st.pauseMenuOpen && !m_open) {
        if (m_audio->IsPlaying()) {
            m_audio->Pause();
            m_pausedByGamePause = true;
        }
    } else if (!st.pauseMenuOpen && m_pausedByGamePause) {
        m_pausedByGamePause = false;
        if (m_audio->IsPaused()) m_audio->Resume();
    }

    // Synchronize automatic game radio mute/resume with active Spotify playback
    m_bridge->SetSpotifyPlaying(m_audio->IsPlaying() || m_audio->IsLoading(), m_cfg.autoResumeRadio);

    if (m_pendingRadioToast) {
        m_pendingRadioToast = false;
        const GameState& gst = m_bridge->State();
        bool rOn = (gst.liveRadioIdx != 255 && gst.liveRadioIdx >= 0);
        TriggerMiniToast("Canlı Radyo", "Live Radio",
                         rOn ? gst.liveRadioName : Tr("Radyo Kapalı", "Radio Off"),
                         "GTA VI Radyo");
    }

    // Auto duck during game speech/dialogue
    m_audio->SetDucking(st.speechActive ? 0.25f : 1.0f);

    // Track finished -> auto advance
    if (m_audio->ConsumeFinishedFlag()) {
        AdvanceTrack(1);
    }
}

void SpotifyUI::HandleTriggersAndInput() {
    HWND hw = FindGameWindow();
    if (hw) {
        RECT rc{};
        GetClientRect(hw, &rc);
        if (rc.right > 200 && rc.bottom > 200) {
            m_winW = float(rc.right);
            m_winH = float(rc.bottom);
        }
        POINT pt{g_rawMouseX.load(std::memory_order_relaxed), g_rawMouseY.load(std::memory_order_relaxed)};
        ScreenToClient(hw, &pt);
        m_curX = std::clamp(float(pt.x) / m_winW, 0.0f, 1.0f);
        m_curY = std::clamp(float(pt.y) / m_winH, 0.0f, 1.0f);
    }

    m_mouseDown = g_rawLeftDown.load(std::memory_order_relaxed);
    m_mouseClicked = g_rawLeftClick.exchange(false, std::memory_order_relaxed);
    m_mouseRightClicked = g_rawRightClick.exchange(false, std::memory_order_relaxed);
    int wd = g_rawWheelDelta.exchange(0, std::memory_order_relaxed);
    m_wheelTicks = wd / WHEEL_DELTA;

    const GameState& st = m_bridge->State();
    ULONGLONG nowMs = GetTickCount64();
    if (st.phoneOpen && !m_prevPhoneOpen && !m_phoneHintShownOnce) {
        m_phoneHintShownOnce = true;
        m_phoneHintEndMs = nowMs + 5000;
    }
    m_prevPhoneOpen = st.phoneOpen;
    bool phoneActive = !m_open && st.phoneOpen && st.phoneOnHomeScreen && (nowMs < m_phoneHintEndMs);
    if (!phoneActive) m_phoneSpotifyFocused = false;
    g_hookPhoneActive.store(phoneActive, std::memory_order_relaxed);
    g_hookWheelActive.store(false, std::memory_order_relaxed);
    m_wheelScrollAccum = 0;
    m_wheelSpotifySelected = false;

    // Phone Spotify Icon click & dynamic hit rect sync
    if (phoneActive) {
        float px = 0.0f, py = 0.0f, szW = 0.0f, szH = 0.0f;
        ComputePhoneSlotRect(st, px, py, szW, szH);
        g_phoneHitX.store(px, std::memory_order_relaxed);
        g_phoneHitY.store(py, std::memory_order_relaxed);
        g_phoneHitHalfW.store(szW * 0.5f, std::memory_order_relaxed);
        g_phoneHitHalfH.store(szH * 0.5f, std::memory_order_relaxed);
        if (m_mouseClicked && fabsf(m_curX - px) < szW * 0.5f && fabsf(m_curY - py) < szH * 0.5f) {
            m_mouseClicked = false;
            m_phoneSpotifyFocused = false;
            SetOpen(true);
            return;
        }
    }
}

void SpotifyUI::HotkeyPressed() {
    if (!m_open && !m_bridge->State().phoneOpen) return;
    ULONGLONG now = GetTickCount64();
    if (now - m_lastToggleMs < 300) return;
    m_lastToggleMs = now;
    ToggleOpen();
}

void SpotifyUI::PollHotkey() {
    // Bazi tuslar (Home gibi) oyunun klavye olaylarina hic dusmuyor; tusun anlik durumunu her karede oku.
    bool down = GameInViewSafe() && (GetAsyncKeyState(m_cfg.hotkeyVK) & 0x8000) != 0;
    if (down && !m_hotkeyWasDown) HotkeyPressed();
    m_hotkeyWasDown = down;
}

void SpotifyUI::TickAndDraw() {
    LoadTextures();
    PollHotkey();
    EnforceListeningRule();
    HandleTriggersAndInput();

    if (m_open) {
        blockGameInput(VH_BLOCK_KEYBOARD | VH_BLOCK_PAD_NAV);
        DrawFullPlayer();
        return;
    }

    const GameState& st = m_bridge->State();
    if (st.phoneOpen && st.phoneOnHomeScreen && GetTickCount64() < m_phoneHintEndMs) DrawPhoneIconOverlay();
    if (m_toastVisible) DrawMiniPlayer();
}

void SpotifyUI::DrawPhoneIconOverlay() {
    const GameState& st = m_bridge->State();
    float cx = 0.0f, cy = 0.0f, w = 0.0f, h = 0.0f;
    ComputePhoneSlotRect(st, cx, cy, w, h);
    float x = cx - w * 0.5f, y = cy - h * 0.5f;
    bool hov = fabsf(m_curX - cx) < w * 0.5f && fabsf(m_curY - cy) < h * 0.5f;

    drawRect(x, y, w, h, hov ? C_CARD_HOV : C_WIN_BG);
    drawRect(x, y, 0.003f, h, C_GREEN);
    float aspect = (m_winW > 1.0f) ? (m_winH / m_winW) : (9.0f / 16.0f);
    float icH = h * 0.72f, icW = icH * aspect;
    int tex = (hov && m_txLogoGlow >= 0) ? m_txLogoGlow : m_txLogo;
    if (tex >= 0) drawImage(tex, x + 0.010f, cy - icH * 0.5f, icW, icH, 1.0f);
    else drawRect(x + 0.010f, cy - icH * 0.5f, icW, icH, C_GREEN);
    float tx = x + 0.010f + icW + 0.008f;
    drawText("KOZMOS M\xC3\x9CZ\xC4\xB0K", tx, y + h * 0.14f, 0.0145f, C_WHITE, 0);
    std::string sub = "[" + m_cfg.hotkeyLabel + "]  " + Tr("ya da t\xC4\xB1kla", "or click");
    drawText(sub.c_str(), tx, y + h * 0.54f, 0.0115f, hov ? C_GREEN_HI : C_TEXT_DIM, 0);
}

void SpotifyUI::DrawRadioWheelSlot() {
    // Positioned below the "ISTEGE BAGLI" line on the Radio Wheel left rail
    float aspect = m_winH / m_winW;
    float sx = 0.155f, sy = 0.342f;
    float dotH = 0.028f, dotW = dotH * aspect;

    // Vertical connector line + glow pill
    drawRect(sx + 0.095f, sy - 0.030f, 0.0018f, 0.028f, 0xFFFFFF80);
    drawRect(sx, sy, 0.195f, 0.046f, 0x0F1316E6);
    drawRect(sx, sy, 0.003f, 0.046f, C_GREEN);
    if (m_txLogoGlow >= 0) drawImage(m_txLogoGlow, sx + 0.008f, sy + 0.009f, dotW, dotH, 1.0f);
    drawText("KOZMOS M\xC3\x9CZ\xC4\xB0K", sx + 0.032f, sy + 0.006f, 0.017f, C_GREEN_HI, 0);
    drawText(Tr("Aşağı Kaydır / [↓]", "Scroll Down / [Down]"), sx + 0.032f, sy + 0.025f, 0.0125f, C_TEXT_DIM, 0);
}

void SpotifyUI::DrawMiniPlayer() {
    ULONGLONG now = GetTickCount64();
    const ULONGLONG fadeInMs = 220;
    const ULONGLONG fadeOutMs = 800;
    if (now >= m_toastHoldUntilMs + fadeOutMs) {
        m_toastVisible = false;
        return;
    }

    float alpha = 1.0f;
    if (now < m_toastStartMs + fadeInMs) {
        float t = float(now - m_toastStartMs) / float(fadeInMs);
        alpha = 1.0f - (1.0f - t) * (1.0f - t) * (1.0f - t);
    } else if (now > m_toastHoldUntilMs) {
        float t = float(now - m_toastHoldUntilMs) / float(fadeOutMs);
        alpha = 1.0f - t * t * (3.0f - 2.0f * t);
    }
    if (alpha <= 0.01f) return;

    const Track* tr = m_data->GetTrack(m_currentTrackIdx);
    std::string titleTxt = !m_toastCustomTitle.empty()
        ? m_toastCustomTitle
        : (tr ? tr->title : std::string("Kozmos M\xC3\xBCzik"));
    std::string subTxt = !m_toastCustomSub.empty()
        ? m_toastCustomSub
        : (tr ? tr->artist : std::string("GTA VI"));

    float aspect = m_winH / m_winW;
    float mw = 0.228f, mh = 0.078f;
    float mx = 0.985f - mw;
    float my = 0.024f - (1.0f - alpha) * 0.008f;

    if (m_txPanel >= 0) drawImage(m_txPanel, mx, my, mw, mh, 0.94f * alpha);
    else drawRect(mx, my, mw, mh, MulAlpha(C_WIN_BG, alpha));
    drawRect(mx, my, mw, 0.0022f, MulAlpha(C_GREEN, alpha));

    float artH = 0.054f, artW = artH * aspect;
    int art = (m_toastCustomTitle.empty() && tr) ? GetArtTex(tr->stationId) : m_txLogo;
    if (art >= 0) drawImage(art, mx + 0.008f, my + 0.012f, artW, artH, alpha);

    float tx = mx + artW + 0.015f;
    if (!m_toastAction.empty()) {
        drawText(m_toastAction.c_str(), tx, my + 0.007f, 0.0115f, MulAlpha(C_GREEN_HI, alpha), 0);
    }
    drawText(TruncUtf8(titleTxt, 25).c_str(), tx, my + 0.022f, 0.015f, MulAlpha(C_WHITE, alpha), 0);
    drawText(TruncUtf8(subTxt, 27).c_str(), tx, my + 0.041f, 0.012f, MulAlpha(C_TEXT_DIM, alpha), 0);

    // Output badge + hotkey hint
    bool inV = m_bridge->State().inVehicle;
    int ic = inV ? m_txCar : m_txHp;
    float icH = 0.015f, icW = icH * aspect;
    if (ic >= 0) drawImage(ic, mx + mw - icW - 0.009f, my + 0.010f, icW, icH, 0.95f * alpha);
    drawText(("[" + m_cfg.hotkeyLabel + "]").c_str(), mx + mw - 0.009f, my + 0.032f, 0.011f, MulAlpha(C_TEXT_MUTE, alpha), 2);

    // Thin progress bar along bottom (only when custom radio toast isn't overriding)
    float pbX = tx, pbW = mw - (tx - mx) - 0.012f, pbY = my + 0.062f;
    drawRect(pbX, pbY, pbW, 0.0035f, MulAlpha(0xFFFFFF2A, alpha));
    if (m_toastCustomTitle.empty() && tr) {
        double pos = m_audio->GetPositionSec();
        double dur = m_audio->GetDurationSec();
        if (dur <= 0.1) dur = tr->durationMs / 1000.0;
        float frac = (dur > 0.1) ? std::clamp(float(pos / dur), 0.0f, 1.0f) : 0.0f;
        if (m_audio->IsLoading()) {
            float t = float((now % 1000) / 1000.0);
            drawRect(pbX + pbW * t * 0.65f, pbY, pbW * 0.35f, 0.0035f, MulAlpha(C_GREEN, alpha));
        } else {
            drawRect(pbX, pbY, pbW * frac, 0.0035f, MulAlpha(C_GREEN, alpha));
        }
    } else {
        drawRect(pbX, pbY, pbW, 0.0035f, MulAlpha(C_GREEN, alpha));
    }
}

void SpotifyUI::DrawFullPlayer() {
    // Dim game backdrop
    drawRect(0.0f, 0.0f, 1.0f, 1.0f, C_BG_DIM);

    float wx = 0.085f, wy = 0.080f, ww = 0.830f, wh = 0.840f;
    drawRect(wx - 0.001f, wy - 0.001f, ww + 0.002f, wh + 0.002f, C_BORDER);
    drawRect(wx, wy, ww, wh, C_WIN_BG);
    drawRect(wx, wy, ww, 0.003f, C_GREEN);

    float barH = 0.112f;
    float sideW = ww * 0.225f;
    float contentH = wh - barH;

    DrawSidebar(wx, wy + 0.003f, sideW, contentH - 0.003f);
    drawRect(wx + sideW, wy + 0.003f, 0.0012f, contentH - 0.003f, C_BORDER);
    DrawMainContent(wx + sideW + 0.002f, wy + 0.003f, ww - sideW - 0.002f, contentH - 0.003f);

    drawRect(wx, wy + contentH, ww, 0.0012f, C_BORDER);
    DrawBottomBar(wx, wy + contentH + 0.001f, ww, barH - 0.001f);

    if (m_modal != Modal::None) DrawModal();

    // Custom crisp pointer cursor rendered above everything
    if (m_txCursor >= 0) {
        float aspect = m_winH / m_winW;
        float ch = 0.028f;
        drawImage(m_txCursor, m_curX - 0.002f, m_curY - 0.002f, ch * aspect, ch, 1.0f);
    } else {
        drawRect(m_curX - 0.003f, m_curY - 0.005f, 0.006f, 0.010f, C_WHITE);
    }
}

void SpotifyUI::DrawSidebar(float sx, float sy, float sw, float sh) {
    float aspect = m_winH / m_winW;
    drawRect(sx, sy, sw, sh, C_SIDE_BG);

    // Brand Row
    float pad = 0.012f;
    float lgH = 0.032f, lgW = lgH * aspect;
    if (m_txLogo >= 0) drawImage(m_txLogo, sx + pad, sy + 0.012f, lgW, lgH, 1.0f);
    drawText("KOZMOS", sx + pad + lgW + 0.008f, sy + 0.011f, 0.018f, C_WHITE, 0);
    drawText("M\xC3\x9CZ\xC4\xB0K", sx + pad + lgW + 0.008f, sy + 0.029f, 0.012f, C_GREEN_HI, 0);

    // Output Status Card + 1-Click Headphone Equip Button
    const GameState& st = m_bridge->State();
    float stY = sy + 0.054f, stH = 0.074f;
    float cardW = sw - pad * 2.0f;
    drawRect(sx + pad, stY, cardW, stH, C_CARD);
    drawRect(sx + pad, stY, 0.0025f, stH, C_GREEN);

    int ic = st.inVehicle ? m_txCar : (st.wearingHeadphones ? m_txHp : m_txHpOff);
    float icH = 0.019f, icW = icH * aspect;
    if (ic >= 0) drawImage(ic, sx + pad + 0.008f, stY + 0.008f, icW, icH, 1.0f);
    const char* statusTxt = st.inVehicle
        ? Tr("Araç Hoparlörü Aktif", "Vehicle Audio Active")
        : (st.wearingHeadphones ? Tr("Kulaklık Takılı", "Headphones Equipped")
                                : Tr("Yürürken Çalıyor", "Playing On Foot"));
    drawText(statusTxt, sx + pad + icW + 0.014f, stY + 0.009f, 0.013f, C_GREEN_HI, 0);

    // Headphone toggle button inside card
    float hbY = stY + 0.038f, hbH = 0.028f;
    bool hbHov = (m_modal == Modal::None) && Hit(m_curX, m_curY, sx + pad + 0.006f, hbY, cardW - 0.012f, hbH);
    drawRect(sx + pad + 0.006f, hbY, cardW - 0.012f, hbH,
             hbHov ? 0x2E353DFF : (st.wearingHeadphones ? C_BTN_GRN_D : C_BTN_AMB_D));
    const char* hpBtnTxt = st.headphonesBusy
        ? Tr("Kulaklık Yükleniyor...", "Equipping Headphones...")
        : (st.wearingHeadphones ? Tr("Kulaklığı Çıkar", "Remove Headphones")
                                : Tr("Kulaklık Tak (görünüm)", "Put On Headphones (look)"));
    drawText(hpBtnTxt, sx + sw * 0.5f, hbY + (hbH - 0.0115f) * 0.42f, 0.0115f, C_WHITE, 1);
    if (hbHov && m_mouseClicked) {
        m_mouseClicked = false;
        m_bridge->RequestToggleHeadphones();
    }

    // Live GTA VI Radio Switcher Card
    float crY = stY + stH + 0.008f, crH = 0.090f;
    bool spotifyBusy = m_audio->IsPlaying() || m_audio->IsLoading();
    bool radioOn = (st.liveRadioIdx != 255 && st.liveRadioIdx >= 0);
    drawRect(sx + pad, crY, cardW, crH, C_CARD);
    drawRect(sx + pad, crY, 0.0025f, crH, radioOn ? C_GREEN : C_BORDER);
    drawText(Tr("CANLI RADYO (OYUN)", "LIVE GAME RADIO"), sx + pad + 0.008f, crY + 0.007f, 0.0105f, C_TEXT_MUTE, 0);

    std::string radioLine = spotifyBusy
        ? Tr("Kozmos M\xC3\xBCzik Aktif (Radyo Sessiz)", "Kozmos Music Active (Radio Muted)")
        : (radioOn ? st.liveRadioName : Tr("Radyo Kapalı", "Radio Off"));
    drawText(TruncUtf8(radioLine, 22).c_str(), sx + pad + 0.008f, crY + 0.025f, 0.0125f,
             spotifyBusy ? C_GREEN_HI : (radioOn ? C_WHITE : C_TEXT_DIM), 0);

    float rbY = crY + 0.052f, rbH = 0.028f;
    float navBtnW = 0.030f;
    float midBtnX = sx + pad + 0.006f + navBtnW + 0.004f;
    float midBtnW = cardW - 0.012f - (navBtnW + 0.004f) * 2.0f;
    float prvX = sx + pad + 0.006f;
    float nxtX = midBtnX + midBtnW + 0.004f;

    bool prvHov = (m_modal == Modal::None) && Hit(m_curX, m_curY, prvX, rbY, navBtnW, rbH);
    bool midHov = (m_modal == Modal::None) && Hit(m_curX, m_curY, midBtnX, rbY, midBtnW, rbH);
    bool nxtHov = (m_modal == Modal::None) && Hit(m_curX, m_curY, nxtX, rbY, navBtnW, rbH);

    drawRect(prvX, rbY, navBtnW, rbH, prvHov ? 0x2E353DFF : 0x22272FFF);
    drawText("<", prvX + navBtnW * 0.5f, rbY + (rbH - 0.012f) * 0.42f, 0.012f, C_WHITE, 1);

    drawRect(midBtnX, rbY, midBtnW, rbH,
             midHov ? 0x2E353DFF : (radioOn ? C_BTN_GRN_D : 0x22272FFF));
    drawText(radioOn ? Tr("Kapat", "Mute") : Tr("Aç / Değiştir", "Turn On"),
             midBtnX + midBtnW * 0.5f, rbY + (rbH - 0.0115f) * 0.42f, 0.0115f, C_WHITE, 1);

    drawRect(nxtX, rbY, navBtnW, rbH, nxtHov ? 0x2E353DFF : 0x22272FFF);
    drawText(">", nxtX + navBtnW * 0.5f, rbY + (rbH - 0.012f) * 0.42f, 0.012f, C_WHITE, 1);

    auto switchLiveRadio = [&](int mode) {
        if (m_audio->IsPlaying()) m_audio->Pause();
        m_bridge->SetSpotifyPlaying(false, m_cfg.autoResumeRadio);
        if (mode == -1 || mode == 1) m_bridge->RequestStepGameRadio(mode);
        else m_bridge->RequestToggleGameRadioMute();
        m_pendingRadioToast = true;
    };
    if (prvHov && m_mouseClicked) { m_mouseClicked = false; switchLiveRadio(-1); }
    else if (nxtHov && m_mouseClicked) { m_mouseClicked = false; switchLiveRadio(+1); }
    else if (midHov && m_mouseClicked) { m_mouseClicked = false; switchLiveRadio(0); }

    // Navigation Tabs
    struct NavItem { Tab tab; const char* tr; const char* en; int tex; };
    NavItem navs[] = {
        {Tab::Home,      "Ana Sayfa",        "Home",        m_txHome},
        {Tab::Albums,    "İstasyon / Albüm", "Stations",    m_txAlbum},
        {Tab::Artists,   "Sanatçılar",       "Artists",     m_txArtist},
        {Tab::AllTracks, "Tüm Şarkılar",     "All Songs",   m_txMusic},
        {Tab::Favorites, "Favorilerim",      "Liked Songs", m_txHeartOn},
        {Tab::MyMusic,   "Kendi Müziklerim", "My MP3s",     m_txPlaylist},
    };
    float ny = crY + crH + 0.010f;
    float rowH = 0.031f;
    for (const auto& nv : navs) {
        bool active = (m_tab == nv.tab) ||
                      (nv.tab == Tab::Albums && m_tab == Tab::AlbumDetail) ||
                      (nv.tab == Tab::Artists && m_tab == Tab::ArtistDetail);
        bool hov = (m_modal == Modal::None) && Hit(m_curX, m_curY, sx + 0.006f, ny, sw - 0.012f, rowH);
        if (active) {
            drawRect(sx + 0.006f, ny, sw - 0.012f, rowH, C_NAV_ACT);
            drawRect(sx + 0.006f, ny + 0.004f, 0.003f, rowH - 0.008f, C_GREEN);
        } else if (hov) {
            drawRect(sx + 0.006f, ny, sw - 0.012f, rowH, C_ROW_HOV);
        }
        float ih = 0.018f, iw = ih * aspect;
        if (nv.tex >= 0) drawImage(nv.tex, sx + pad + 0.004f, ny + (rowH - ih) * 0.5f, iw, ih, active ? 1.0f : 0.78f);
        drawText(Tr(nv.tr, nv.en), sx + pad + iw + 0.012f, ny + 0.007f, 0.014f, active ? C_WHITE : C_TEXT_DIM, 0);
        if (nv.tab == Tab::Favorites && !m_data->Favorites().empty()) {
            drawText(std::to_string(m_data->Favorites().size()).c_str(), sx + sw - pad - 0.004f, ny + 0.008f, 0.012f, C_GREEN, 2);
        }
        if (hov && m_mouseClicked) {
            m_mouseClicked = false;
            m_tab = nv.tab;
            m_scrollY = 0.0f;
            m_searchActive = false;
            if (nv.tab == Tab::MyMusic) {
                m_data->RescanCustomMusic();
                m_cachedSearchIndices.clear();
                m_cachedArtistIndices.clear();
            }
        }
        ny += rowH + 0.002f;
    }

    // Playlists Header + "+ Yeni Album" Button
    ny += 0.010f;
    drawRect(sx + pad, ny, cardW, 0.001f, C_BORDER);
    ny += 0.010f;
    drawText(Tr("ÇALMA LİSTELERİM", "MY PLAYLISTS"), sx + pad, ny + 0.004f, 0.012f, C_TEXT_MUTE, 0);

    float addBtnW = 0.072f, addBtnH = 0.025f;
    float addX = sx + sw - pad - addBtnW;
    bool addHov = (m_modal == Modal::None) && Hit(m_curX, m_curY, addX, ny, addBtnW, addBtnH);
    drawRect(addX, ny, addBtnW, addBtnH, addHov ? C_GREEN : C_BTN_GRN_D);
    drawText(Tr("+ Yeni Albüm", "+ New Album"), addX + addBtnW * 0.5f, ny + 0.005f, 0.012f,
             addHov ? 0x090A0CFF : C_WHITE, 1);
    if (addHov && m_mouseClicked) {
        m_mouseClicked = false;
        m_modal = Modal::NewPlaylist;
        m_modalTrackKey.clear();
        m_modalInput.clear();
    }

    ny += 0.032f;
    float listH = (sy + sh) - ny - 0.008f;
    const auto& pls = m_data->Playlists();
    if (pls.empty()) {
        drawText(Tr("Henüz özel liste yok", "No playlists yet"), sx + pad, ny + 0.010f, 0.0125f, C_TEXT_MUTE, 0);
        return;
    }

    if (m_modal == Modal::None && Hit(m_curX, m_curY, sx, ny, sw, listH) && m_wheelTicks != 0) {
        m_sideScrollY = std::clamp(m_sideScrollY - float(m_wheelTicks) * 0.04f, 0.0f, (std::max)(0.0f, float(pls.size()) * 0.034f - listH));
        m_wheelTicks = 0;
    }

    for (size_t i = 0; i < pls.size(); ++i) {
        float py = ny + float(i) * 0.034f - m_sideScrollY;
        if (py + 0.032f < ny || py + 0.032f > sy + sh) continue;
        bool active = (m_tab == Tab::PlaylistDetail && m_detailPlaylistIdx == int(i));
        bool hov = (m_modal == Modal::None) && Hit(m_curX, m_curY, sx + 0.006f, py, sw - 0.012f, 0.031f);
        if (active) drawRect(sx + 0.006f, py, sw - 0.012f, 0.031f, C_NAV_ACT);
        else if (hov) drawRect(sx + 0.006f, py, sw - 0.012f, 0.031f, C_ROW_HOV);

        float ih = 0.016f, iw = ih * aspect;
        if (m_txPlaylist >= 0) drawImage(m_txPlaylist, sx + pad, py + 0.007f, iw, ih, 0.85f);
        drawText(TruncUtf8(pls[i].name, 18).c_str(), sx + pad + iw + 0.009f, py + 0.0065f, 0.014f,
                 active ? C_GREEN_HI : C_TEXT_DIM, 0);
        drawText(std::to_string(pls[i].trackKeys.size()).c_str(), sx + sw - pad - 0.004f, py + 0.008f, 0.012f, C_TEXT_MUTE, 2);

        if (hov && m_mouseClicked) {
            m_mouseClicked = false;
            m_detailPlaylistIdx = int(i);
            m_tab = Tab::PlaylistDetail;
            m_scrollY = 0.0f;
            m_searchActive = false;
        }
    }
}

void SpotifyUI::DrawMainContent(float mx, float my, float mw, float mh) {
    float aspect = m_winH / m_winW;
    float pad = 0.016f;
    float innerW = mw - pad * 2.0f;

    // Multimedia top bar with "Klasörden Aç (MP3)" & "Yenile"
    float hdrTop = my + 0.010f, hdrH = 0.032f;
    float openBtnW = 0.132f, refBtnW = 0.068f;
    float refX = mx + mw - pad - refBtnW;
    float openX = refX - openBtnW - 0.006f;
    bool openHov = (m_modal == Modal::None) && Hit(m_curX, m_curY, openX, hdrTop, openBtnW, hdrH);
    bool refHov = (m_modal == Modal::None) && Hit(m_curX, m_curY, refX, hdrTop, refBtnW, hdrH);
    drawText(Tr("MULTİMEDYA", "MULTIMEDIA"), mx + pad, hdrTop + 0.007f, 0.012f, C_TEXT_MUTE, 0);
    drawRect(openX, hdrTop, openBtnW, hdrH, openHov ? C_GREEN : C_BTN_GRN_D);
    drawText(Tr("Klasörden Aç (MP3)", "Open Folder (MP3)"), openX + openBtnW * 0.5f, hdrTop + 0.0075f, 0.012f,
             openHov ? 0x090B0CFF : C_WHITE, 1);
    drawRect(refX, hdrTop, refBtnW, hdrH, refHov ? 0x383E46FF : 0x262A30FF);
    drawText(Tr("Yenile", "Refresh"), refX + refBtnW * 0.5f, hdrTop + 0.0075f, 0.012f, C_WHITE, 1);
    drawRect(mx + pad, hdrTop + hdrH + 0.005f, innerW, 0.001f, C_BORDER);

    if (openHov && m_mouseClicked) {
        m_mouseClicked = false;
        SHCreateDirectoryExW(nullptr, m_data->CustomMusicDir().c_str(), nullptr);
        ShellExecuteW(nullptr, L"open", m_data->CustomMusicDir().c_str(), nullptr, nullptr, SW_SHOWNORMAL);
        m_statusMsg = Tr("CustomMusic klasörü açıldı — MP3 dosyalarını atıp Yenile'ye basın.",
                         "CustomMusic folder opened — drop MP3 files and press Refresh.");
        m_statusMsgUntil = GetTickCount64() + 5000;
    } else if (refHov && m_mouseClicked) {
        m_mouseClicked = false;
        int n = m_data->RescanCustomMusic();
        m_cachedSearchIndices.clear();
        m_cachedArtistIndices.clear();
        m_detailStationIdx = -1;
        m_detailArtistIdx = -1;
        m_statusMsg = Tr("Klasör tarandı: ", "Folder scanned: ") + std::to_string(n) + Tr(" özel MP3/ses dosyası", " custom track(s)");
        m_statusMsgUntil = GetTickCount64() + 4000;
    }

    float topY = hdrTop + hdrH + 0.012f;
    if (m_statusMsgUntil > GetTickCount64() && !m_statusMsg.empty()) {
        drawRect(mx + pad, topY, innerW, 0.030f, C_BTN_AMB_D);
        drawRect(mx + pad, topY, 0.003f, 0.030f, C_AMBER);
        drawText(m_statusMsg.c_str(), mx + pad + 0.010f, topY + 0.0065f, 0.0135f, C_AMBER, 0);
        topY += 0.036f;
    }

    auto scrollInContent = [&](float totalH, float viewH) {
        if (m_modal == Modal::None && Hit(m_curX, m_curY, mx, topY, mw, viewH) && m_wheelTicks != 0) {
            m_scrollY = std::clamp(m_scrollY - float(m_wheelTicks) * 0.065f, 0.0f, (std::max)(0.0f, totalH - viewH));
            m_wheelTicks = 0;
        }
        if (totalH > viewH + 0.005f) {
            float sbX = mx + mw - 0.006f, sbY = topY + 0.004f, sbH = viewH - 0.010f;
            float thumbH = (std::max)(0.030f, sbH * viewH / totalH);
            float frac = m_scrollY / (totalH - viewH);
            drawRect(sbX, sbY, 0.003f, sbH, 0xFFFFFF18);
            drawRect(sbX, sbY + (sbH - thumbH) * frac, 0.003f, thumbH, C_GREEN);
        }
    };

    if (m_tab == Tab::Home) {
        float y = topY - m_scrollY;
        float viewH = (my + mh) - topY;
        const auto& recs = m_data->Prefs().recentKeys;
        const auto& sts = m_data->Stations();

        float totalH = 0.042f;
        if (y >= topY - 0.002f && y + 0.028f <= my + mh - 0.006f) {
            drawText(Tr("İyi Dinlemeler • GTA VI Müzik", "Good Listening • GTA VI Music"), mx + pad, y, 0.020f, C_WHITE, 0);
        }
        y += 0.036f;

        if (!recs.empty()) {
            if (y >= topY - 0.002f && y + 0.022f <= my + mh - 0.006f) {
                drawText(Tr("Son Çalınanlar", "Recently Played"), mx + pad, y, 0.015f, C_TEXT_DIM, 0);
            }
            y += 0.024f;
            float pillH = 0.046f, pillW = (innerW - 0.024f) / 3.0f;
            int nRec = (std::min)(6, int(recs.size()));
            for (int r = 0; r < nRec; ++r) {
                int tid = m_data->FindTrackIndexByKey(recs[r]);
                const Track* tr = m_data->GetTrack(tid);
                if (!tr) continue;
                int col = r % 3, row = r / 3;
                float px = mx + pad + float(col) * (pillW + 0.012f);
                float py = y + float(row) * (pillH + 0.008f);
                if (py >= topY - 0.002f && py + pillH <= my + mh - 0.006f) {
                    bool hov = (m_modal == Modal::None) && Hit(m_curX, m_curY, px, py, pillW, pillH);
                    drawRect(px, py, pillW, pillH, hov ? C_CARD_HOV : C_CARD);
                    float ah = pillH - 0.008f, aw = ah * aspect;
                    int art = GetArtTex(tr->stationId);
                    if (art >= 0) drawImage(art, px + 0.004f, py + 0.004f, aw, ah, 1.0f);
                    drawText(TruncUtf8(tr->title, 20).c_str(), px + aw + 0.010f, py + 0.008f, 0.013f, C_WHITE, 0);
                    drawText(TruncUtf8(tr->artist, 22).c_str(), px + aw + 0.010f, py + 0.025f, 0.011f, C_TEXT_DIM, 0);
                    if (hov && m_mouseClicked) {
                        m_mouseClicked = false;
                        int stIdx = m_data->FindStationIndex(tr->stationId);
                        if (stIdx >= 0) {
                            const auto& vec = sts[stIdx].trackIndices;
                            auto it = std::find(vec.begin(), vec.end(), tid);
                            PlayTrackByIndex(tid, vec, it != vec.end() ? int(it - vec.begin()) : 0);
                        } else {
                            PlayTrackByIndex(tid, {tid}, 0);
                        }
                    }
                }
            }
            int recRows = (nRec + 2) / 3;
            y += float(recRows) * (pillH + 0.008f) + 0.014f;
            totalH += 0.038f + float(recRows) * (pillH + 0.008f);
        }

        if (y >= topY - 0.002f && y + 0.024f <= my + mh - 0.006f) {
            drawText(Tr("Radyo İstasyonları & Albümler", "Radio Stations & Albums"), mx + pad, y, 0.016f, C_WHITE, 0);
        }
        y += 0.028f;
        totalH += 0.028f;

        int cols = 4;
        float gap = 0.012f;
        float cw = (innerW - gap * float(cols - 1)) / float(cols);
        float ch = 0.195f;
        int nCards = (std::min)(12, int(sts.size()));
        for (int i = 0; i < nCards; ++i) {
            int c = i % cols, r = i / cols;
            float cx = mx + pad + float(c) * (cw + gap);
            float cy = y + float(r) * (ch + gap);
            if (cy < topY - 0.002f || cy + ch > my + mh - 0.010f) continue;
            bool hov = (m_modal == Modal::None) && Hit(m_curX, m_curY, cx, cy, cw, ch);
            int bg = hov ? m_txCardHov : m_txCard;
            if (bg >= 0) drawImage(bg, cx, cy, cw, ch, 0.96f);
            else drawRect(cx, cy, cw, ch, hov ? C_CARD_HOV : C_CARD);

            float artH = 0.115f, artW = artH * aspect;
            int art = GetArtTex(sts[i].stationId);
            if (art >= 0) drawImage(art, cx + (cw - artW) * 0.5f, cy + 0.010f, artW, artH, 1.0f);
            drawText(TruncUtf8(sts[i].stationName, 19).c_str(), cx + 0.010f, cy + 0.133f, 0.014f, C_WHITE, 0);
            std::string sub = std::to_string(sts[i].trackIndices.size()) + " " + Tr("şarkı", "tracks") + " • " + sts[i].genre;
            drawText(TruncUtf8(sub, 24).c_str(), cx + 0.010f, cy + 0.155f, 0.0115f, C_TEXT_DIM, 0);

            if (hov && m_mouseClicked) {
                m_mouseClicked = false;
                m_detailStationIdx = i;
                m_tab = Tab::AlbumDetail;
                m_scrollY = 0.0f;
            }
        }
        int gridRows = (nCards + cols - 1) / cols;
        totalH += float(gridRows) * (ch + gap) + 0.02f;
        scrollInContent(totalH, viewH);
        return;
    }

    if (m_tab == Tab::Albums) {
        const auto& sts = m_data->Stations();
        drawText(Tr("Tüm İstasyonlar & Albümler", "All Stations & Albums"), mx + pad, topY, 0.020f, C_WHITE, 0);
        float y0 = topY + 0.036f;
        float viewH = (my + mh) - y0;
        int cols = 4;
        float gap = 0.012f;
        float cw = (innerW - gap * float(cols - 1)) / float(cols);
        float ch = 0.195f;
        int rows = (int(sts.size()) + cols - 1) / cols;
        scrollInContent(float(rows) * (ch + gap) + 0.02f, viewH);

        for (size_t i = 0; i < sts.size(); ++i) {
            int c = int(i) % cols, r = int(i) / cols;
            float cx = mx + pad + float(c) * (cw + gap);
            float cy = y0 + float(r) * (ch + gap) - m_scrollY;
            if (cy < y0 - 0.002f || cy + ch > my + mh - 0.010f) continue;
            bool hov = (m_modal == Modal::None) && Hit(m_curX, m_curY, cx, cy, cw, ch);
            int bg = hov ? m_txCardHov : m_txCard;
            if (bg >= 0) drawImage(bg, cx, cy, cw, ch, 0.96f);
            else drawRect(cx, cy, cw, ch, hov ? C_CARD_HOV : C_CARD);

            float artH = 0.115f, artW = artH * aspect;
            int art = GetArtTex(sts[i].stationId);
            if (art >= 0) drawImage(art, cx + (cw - artW) * 0.5f, cy + 0.010f, artW, artH, 1.0f);
            drawText(TruncUtf8(sts[i].stationName, 19).c_str(), cx + 0.010f, cy + 0.133f, 0.014f, C_WHITE, 0);
            std::string sub = std::to_string(sts[i].trackIndices.size()) + " " + Tr("şarkı", "tracks");
            drawText(sub.c_str(), cx + 0.010f, cy + 0.155f, 0.0115f, C_TEXT_DIM, 0);

            if (hov && m_mouseClicked) {
                m_mouseClicked = false;
                m_detailStationIdx = int(i);
                m_tab = Tab::AlbumDetail;
                m_scrollY = 0.0f;
            }
        }
        return;
    }

    if (m_tab == Tab::Artists) {
        // Search box for artists
        float sbH = 0.036f;
        bool sbHov = (m_modal == Modal::None) && Hit(m_curX, m_curY, mx + pad, topY, innerW, sbH);
        drawRect(mx + pad, topY, innerW, sbH, m_searchActive ? 0x2B3038FF : C_CARD);
        if (m_searchActive) drawRect(mx + pad, topY + sbH - 0.002f, innerW, 0.002f, C_GREEN);
        float sih = 0.018f, siw = sih * aspect;
        if (m_txSearch >= 0) drawImage(m_txSearch, mx + pad + 0.010f, topY + 0.009f, siw, sih, 0.85f);
        std::string sDisp = m_searchText.empty() ? Tr("Sanatçı ara... (tıklayıp yazın)", "Search artist... (click to type)")
                                                 : (m_searchText + (m_searchActive ? "|" : ""));
        drawText(sDisp.c_str(), mx + pad + siw + 0.018f, topY + 0.009f, 0.0145f,
                 m_searchText.empty() ? C_TEXT_MUTE : C_WHITE, 0);
        if (sbHov && m_mouseClicked) { m_mouseClicked = false; m_searchActive = true; }
        else if (!sbHov && m_mouseClicked && m_modal == Modal::None) m_searchActive = false;

        std::string q = ToLowerAsciiTr(m_searchText);
        if (q != m_cachedArtistQuery || m_cachedArtistIndices.empty()) {
            m_cachedArtistQuery = q;
            m_cachedArtistIndices.clear();
            const auto& arts = m_data->Artists();
            for (size_t i = 0; i < arts.size(); ++i) {
                if (q.empty() || ToLowerAsciiTr(arts[i].name).find(q) != std::string::npos) {
                    m_cachedArtistIndices.push_back(int(i));
                }
            }
        }

        float y0 = topY + sbH + 0.012f;
        float viewH = (my + mh) - y0;
        float rh = 0.040f;
        scrollInContent(float(m_cachedArtistIndices.size()) * rh + 0.01f, viewH);
        const auto& arts = m_data->Artists();

        for (size_t k = 0; k < m_cachedArtistIndices.size(); ++k) {
            float ry = y0 + float(k) * rh - m_scrollY;
            if (ry < y0 - 0.002f || ry + rh > my + mh - 0.006f) continue;
            const auto& ag = arts[m_cachedArtistIndices[k]];
            bool hov = (m_modal == Modal::None) && Hit(m_curX, m_curY, mx + pad, ry, innerW, rh - 0.003f);
            drawRect(mx + pad, ry, innerW, rh - 0.003f, hov ? C_CARD_HOV : C_CARD);
            float ih = 0.020f, iw = ih * aspect;
            if (m_txArtist >= 0) drawImage(m_txArtist, mx + pad + 0.010f, ry + 0.009f, iw, ih, 0.85f);
            drawText(TruncUtf8(ag.name, 46).c_str(), mx + pad + iw + 0.018f, ry + 0.009f, 0.015f, C_WHITE, 0);
            std::string cnt = std::to_string(ag.trackIndices.size()) + " " + Tr("sarki", "tracks");
            drawText(cnt.c_str(), mx + pad + innerW - 0.012f, ry + 0.010f, 0.013f, C_GREEN_HI, 2);

            if (hov && m_mouseClicked) {
                m_mouseClicked = false;
                m_detailArtistIdx = m_cachedArtistIndices[k];
                m_tab = Tab::ArtistDetail;
                m_scrollY = 0.0f;
                m_searchActive = false;
            }
        }
        return;
    }

    if (m_tab == Tab::AllTracks) {
        float sbH = 0.036f;
        bool sbHov = (m_modal == Modal::None) && Hit(m_curX, m_curY, mx + pad, topY, innerW, sbH);
        drawRect(mx + pad, topY, innerW, sbH, m_searchActive ? 0x2B3038FF : C_CARD);
        if (m_searchActive) drawRect(mx + pad, topY + sbH - 0.002f, innerW, 0.002f, C_GREEN);
        float sih = 0.018f, siw = sih * aspect;
        if (m_txSearch >= 0) drawImage(m_txSearch, mx + pad + 0.010f, topY + 0.009f, siw, sih, 0.85f);
        std::string sDisp = m_searchText.empty() ? Tr("Şarkı, sanatçı veya istasyon ara... (tıklayıp yazın)", "Search song, artist or station...")
                                                 : (m_searchText + (m_searchActive ? "|" : ""));
        drawText(sDisp.c_str(), mx + pad + siw + 0.018f, topY + 0.009f, 0.0145f,
                 m_searchText.empty() ? C_TEXT_MUTE : C_WHITE, 0);
        if (sbHov && m_mouseClicked) { m_mouseClicked = false; m_searchActive = true; }
        else if (!sbHov && m_mouseClicked && m_modal == Modal::None) m_searchActive = false;

        std::string q = ToLowerAsciiTr(m_searchText);
        if (q != m_cachedSearchQuery || m_cachedSearchIndices.empty()) {
            m_cachedSearchQuery = q;
            m_cachedSearchIndices.clear();
            const auto& trs = m_data->Tracks();
            for (const auto& t : trs) {
                if (q.empty() ||
                    ToLowerAsciiTr(t.title).find(q) != std::string::npos ||
                    ToLowerAsciiTr(t.artist).find(q) != std::string::npos ||
                    ToLowerAsciiTr(t.stationName).find(q) != std::string::npos) {
                    m_cachedSearchIndices.push_back(t.index);
                }
            }
        }
        float y0 = topY + sbH + 0.012f;
        DrawTrackTable(mx + pad, y0, innerW, (my + mh) - y0, m_cachedSearchIndices, -1);
        return;
    }

    // Hero Detail Pages: AlbumDetail, ArtistDetail, Favorites, PlaylistDetail
    std::string heroTag, heroTitle, heroSub;
    std::string heroArtId = "art_playlist";
    std::vector<int> listIndices;
    int ownedPlIdx = -1;

    if (m_tab == Tab::AlbumDetail && m_detailStationIdx >= 0 && m_detailStationIdx < int(m_data->Stations().size())) {
        const auto& st = m_data->Stations()[m_detailStationIdx];
        heroTag = Tr("RADYO İSTASYONU / ALBÜM", "RADIO STATION / ALBUM");
        heroTitle = st.stationName;
        heroSub = st.genre + " • " + std::to_string(st.trackIndices.size()) + " " + Tr("şarkı", "tracks");
        heroArtId = st.stationId;
        listIndices = st.trackIndices;
    } else if (m_tab == Tab::ArtistDetail && m_detailArtistIdx >= 0 && m_detailArtistIdx < int(m_data->Artists().size())) {
        const auto& ag = m_data->Artists()[m_detailArtistIdx];
        heroTag = Tr("SANATÇI", "ARTIST");
        heroTitle = ag.name;
        heroSub = std::to_string(ag.trackIndices.size()) + " " + Tr("şarkı", "tracks");
        if (!ag.trackIndices.empty()) {
            if (const Track* t0 = m_data->GetTrack(ag.trackIndices[0])) heroArtId = t0->stationId;
        }
        listIndices = ag.trackIndices;
    } else if (m_tab == Tab::Favorites) {
        heroTag = Tr("KOLEKSİYON", "COLLECTION");
        heroTitle = Tr("Favorilerim", "Liked Songs");
        heroArtId = "art_favorites";
        for (const auto& k : m_data->Favorites()) {
            int tid = m_data->FindTrackIndexByKey(k);
            if (tid >= 0) listIndices.push_back(tid);
        }
        heroSub = std::to_string(listIndices.size()) + " " + Tr("beğenilen şarkı", "liked songs");
    } else if (m_tab == Tab::MyMusic) {
        listIndices = m_data->CustomTrackIndices();
        heroTag = Tr("KİŞİSEL ARŞİV • MP3 / WAV / FLAC", "PERSONAL ARCHIVE • MP3 / WAV / FLAC");
        heroTitle = Tr("Kendi Müziklerim", "My Music");
        heroArtId = "art_custom";
        heroSub = std::to_string(listIndices.size()) + " " + Tr("özel dosya  •  CustomMusic klasörü", "custom files  •  CustomMusic folder");
    } else if (m_tab == Tab::PlaylistDetail && m_detailPlaylistIdx >= 0 && m_detailPlaylistIdx < int(m_data->Playlists().size())) {
        ownedPlIdx = m_detailPlaylistIdx;
        const auto& pl = m_data->Playlists()[m_detailPlaylistIdx];
        heroTag = Tr("ÇALMA LİSTESİ / ALBÜM", "CUSTOM PLAYLIST / ALBUM");
        heroTitle = pl.name;
        heroArtId = "art_playlist";
        for (const auto& k : pl.trackKeys) {
            int tid = m_data->FindTrackIndexByKey(k);
            if (tid >= 0) listIndices.push_back(tid);
        }
        heroSub = std::to_string(listIndices.size()) + " " + Tr("şarkı", "tracks");
    }

    float heroH = 0.145f;
    float artH = 0.118f, artW = artH * aspect;
    int hArt = GetArtTex(heroArtId);
    drawRect(mx + pad, topY, innerW, heroH, 0x1E242BFF);
    if (hArt >= 0) drawImage(hArt, mx + pad + 0.014f, topY + 0.013f, artW, artH, 1.0f);

    float tx = mx + pad + artW + 0.028f;
    drawText(heroTag.c_str(), tx, topY + 0.014f, 0.012f, C_GREEN_HI, 0);
    drawText(TruncUtf8(heroTitle, 32).c_str(), tx, topY + 0.032f, 0.026f, C_WHITE, 0);
    drawText(heroSub.c_str(), tx, topY + 0.068f, 0.0135f, C_TEXT_DIM, 0);

    // Action buttons: Play All & Shuffle + Rename/Delete for user playlists
    float by = topY + 0.095f, bh = 0.036f;
    float playW = 0.088f;
    bool pHov = (m_modal == Modal::None) && Hit(m_curX, m_curY, tx, by, playW, bh);
    drawRect(tx, by, playW, bh, pHov ? C_GREEN_HI : C_GREEN);
    drawText(Tr("ÇAL", "PLAY"), tx + playW * 0.5f, by + 0.0085f, 0.0145f, 0x090B0CFF, 1);
    if (pHov && m_mouseClicked) {
        m_mouseClicked = false;
        BuildQueueAndPlay(listIndices, 0, false);
    }

    float shX = tx + playW + 0.010f, shW = 0.096f;
    bool sHov = (m_modal == Modal::None) && Hit(m_curX, m_curY, shX, by, shW, bh);
    drawRect(shX, by, shW, bh, sHov ? 0x383E46FF : 0x262A30FF);
    drawText(Tr("KARIŞTIR", "SHUFFLE"), shX + shW * 0.5f, by + 0.0085f, 0.014f, C_WHITE, 1);
    if (sHov && m_mouseClicked) {
        m_mouseClicked = false;
        BuildQueueAndPlay(listIndices, -1, true);
    }

    if (ownedPlIdx >= 0) {
        float rnX = shX + shW + 0.010f, rnW = 0.105f;
        bool rHov = (m_modal == Modal::None) && Hit(m_curX, m_curY, rnX, by, rnW, bh);
        drawRect(rnX, by, rnW, bh, rHov ? 0x383E46FF : 0x262A30FF);
        drawText(Tr("Yeniden Adlandır", "Rename"), rnX + rnW * 0.5f, by + 0.009f, 0.013f, C_WHITE, 1);
        if (rHov && m_mouseClicked) {
            m_mouseClicked = false;
            m_modal = Modal::RenamePlaylist;
            m_modalTargetPlIdx = ownedPlIdx;
            m_modalInput = heroTitle;
        }

        float dlX = rnX + rnW + 0.008f, dlW = 0.056f;
        bool dHov = (m_modal == Modal::None) && Hit(m_curX, m_curY, dlX, by, dlW, bh);
        drawRect(dlX, by, dlW, bh, dHov ? C_RED : 0x421E24F5);
        drawText(Tr("Sil", "Delete"), dlX + dlW * 0.5f, by + 0.009f, 0.013f, C_WHITE, 1);
        if (dHov && m_mouseClicked) {
            m_mouseClicked = false;
            m_data->DeletePlaylist(ownedPlIdx);
            m_detailPlaylistIdx = -1;
            m_tab = Tab::Home;
            return;
        }
    }

    float tblY = topY + heroH + 0.012f;
    if (m_tab == Tab::MyMusic && listIndices.empty()) {
        float boxH = (my + mh) - tblY - 0.012f;
        drawRect(mx + pad, tblY, innerW, boxH, C_CARD);
        drawText(Tr("Henüz özel müzik dosyası yok", "No custom music files yet"), mx + pad + innerW * 0.5f, tblY + 0.06f, 0.018f, C_WHITE, 1);
        drawText(Tr("CustomMusic klasörüne .mp3 / .wav / .m4a / .flac dosyalarını atıp yukarıdaki 'Yenile' butonuna basın.",
                    "Drop .mp3 / .wav / .m4a / .flac files into CustomMusic folder and click 'Refresh' above."),
                 mx + pad + innerW * 0.5f, tblY + 0.105f, 0.013f, C_TEXT_DIM, 1);
        float bw = 0.16f, bhBox = 0.038f, bxBox = mx + pad + (innerW - bw) * 0.5f, byBox = tblY + 0.155f;
        bool bHov = (m_modal == Modal::None) && Hit(m_curX, m_curY, bxBox, byBox, bw, bhBox);
        drawRect(bxBox, byBox, bw, bhBox, bHov ? C_GREEN_HI : C_GREEN);
        drawText(Tr("Klasörü Aç", "Open Folder"), bxBox + bw * 0.5f, byBox + 0.009f, 0.014f, 0x090B0CFF, 1);
        if (bHov && m_mouseClicked) {
            m_mouseClicked = false;
            SHCreateDirectoryExW(nullptr, m_data->CustomMusicDir().c_str(), nullptr);
            ShellExecuteW(nullptr, L"open", m_data->CustomMusicDir().c_str(), nullptr, nullptr, SW_SHOWNORMAL);
        }
        return;
    }
    DrawTrackTable(mx + pad, tblY, innerW, (my + mh) - tblY, listIndices, ownedPlIdx);
}

void SpotifyUI::DrawTrackTable(float x, float y, float w, float h, const std::vector<int>& indices, int playlistIdxIfOwned) {
    float aspect = m_winH / m_winW;
    if (indices.empty()) {
        drawText(Tr("Burada henüz şarkı yok.", "No tracks here yet."), x + w * 0.5f, y + 0.04f, 0.016f, C_TEXT_MUTE, 1);
        return;
    }

    // Header row
    float hdrH = 0.028f;
    drawText("#", x + 0.012f, y + 0.004f, 0.0125f, C_TEXT_MUTE, 0);
    drawText(Tr("ŞARKI & SANATÇI", "TITLE & ARTIST"), x + 0.044f, y + 0.004f, 0.0125f, C_TEXT_MUTE, 0);
    drawText(Tr("İSTASYON", "STATION"), x + w * 0.55f, y + 0.004f, 0.0125f, C_TEXT_MUTE, 0);
    drawText(Tr("SÜRE", "TIME"), x + w - 0.095f, y + 0.004f, 0.0125f, C_TEXT_MUTE, 2);
    drawRect(x, y + hdrH, w, 0.001f, C_BORDER);

    float listY = y + hdrH + 0.004f;
    float viewH = h - hdrH - 0.004f;
    float rowH = 0.046f;
    float totalH = float(indices.size()) * rowH;

    if (m_modal == Modal::None && Hit(m_curX, m_curY, x, listY, w, viewH) && m_wheelTicks != 0) {
        m_scrollY = std::clamp(m_scrollY - float(m_wheelTicks) * 0.065f, 0.0f, (std::max)(0.0f, totalH - viewH));
        m_wheelTicks = 0;
    }

    int firstRow = (std::max)(0, int(m_scrollY / rowH));
    int maxVisible = int(viewH / rowH) + 2;
    int lastRow = (std::min)(int(indices.size()), firstRow + maxVisible);

    for (int i = firstRow; i < lastRow; ++i) {
        float ry = listY + float(i) * rowH - m_scrollY;
        if (ry < listY - 0.002f || ry + rowH > y + h - 0.004f) continue;
        int tid = indices[i];
        const Track* tr = m_data->GetTrack(tid);
        if (!tr) continue;

        bool isCur = (tid == m_currentTrackIdx);
        bool playingNow = isCur && m_audio->IsPlaying();
        bool hov = (m_modal == Modal::None) && Hit(m_curX, m_curY, x, ry, w - 0.008f, rowH - 0.003f);

        if (isCur) drawRect(x, ry, w - 0.008f, rowH - 0.003f, C_ROW_PLAY);
        else if (hov) drawRect(x, ry, w - 0.008f, rowH - 0.003f, C_ROW_HOV);

        // Index or animated 3-bar equalizer
        if (playingNow) {
            float lvl = m_audio->GetLevel();
            ULONGLONG t = GetTickCount64();
            for (int b = 0; b < 3; ++b) {
                float ph = 0.5f + 0.5f * sinf(float(t) * 0.014f + float(b) * 2.1f);
                float bh = (0.006f + 0.015f * ph * (0.35f + 0.65f * lvl));
                drawRect(x + 0.008f + float(b) * 0.0045f, ry + rowH * 0.5f + 0.008f - bh, 0.0028f, bh, C_GREEN_HI);
            }
        } else {
            drawText(std::to_string(i + 1).c_str(), x + 0.010f, ry + 0.013f, 0.013f, isCur ? C_GREEN_HI : C_TEXT_MUTE, 0);
        }

        // Cover thumbnail
        float ah = 0.034f, aw = ah * aspect;
        int art = GetArtTex(tr->stationId);
        if (art >= 0) drawImage(art, x + 0.042f, ry + 0.0045f, aw, ah, 1.0f);

        // Title + Artist
        float tx = x + 0.042f + aw + 0.010f;
        drawText(TruncUtf8(tr->title, 34).c_str(), tx, ry + 0.006f, 0.0145f, isCur ? C_GREEN_HI : C_WHITE, 0);
        drawText(TruncUtf8(tr->artist, 38).c_str(), tx, ry + 0.0235f, 0.012f, C_TEXT_DIM, 0);

        // Station
        drawText(TruncUtf8(tr->stationName, 20).c_str(), x + w * 0.55f, ry + 0.014f, 0.013f, C_TEXT_DIM, 0);

        // Duration
        drawText(FmtSec(tr->durationMs / 1000).c_str(), x + w - 0.095f, ry + 0.014f, 0.013f, C_TEXT_DIM, 2);

        // Heart (Favorite) button
        float ih = 0.019f, iw = ih * aspect;
        float hX = x + w - 0.078f, hY = ry + (rowH - ih) * 0.5f;
        bool isFav = m_data->IsFavorite(tr->key);
        bool favHov = (m_modal == Modal::None) && Hit(m_curX, m_curY, hX - 0.004f, hY - 0.004f, iw + 0.008f, ih + 0.008f);
        int hTex = isFav ? m_txHeartOn : m_txHeart;
        if (hTex >= 0) drawImage(hTex, hX, hY, iw, ih, (isFav || favHov) ? 1.0f : 0.65f);
        if (favHov && m_mouseClicked) {
            m_mouseClicked = false;
            m_data->ToggleFavorite(tr->key);
            continue;
        }

        // "+" Add to Playlist button
        float pX = x + w - 0.050f, pY = hY;
        bool plusHov = (m_modal == Modal::None) && Hit(m_curX, m_curY, pX - 0.004f, pY - 0.004f, iw + 0.008f, ih + 0.008f);
        if (m_txPlus >= 0) drawImage(m_txPlus, pX, pY, iw, ih, plusHov ? 1.0f : 0.72f);
        if (plusHov && m_mouseClicked) {
            m_mouseClicked = false;
            m_modal = Modal::AddToPlaylist;
            m_modalTrackKey = tr->key;
            continue;
        }

        // Remove from owned playlist ("x") button
        if (playlistIdxIfOwned >= 0) {
            float dX = x + w - 0.024f, dY = hY;
            bool delHov = (m_modal == Modal::None) && Hit(m_curX, m_curY, dX - 0.004f, dY - 0.004f, iw + 0.008f, ih + 0.008f);
            if (m_txTrash >= 0) drawImage(m_txTrash, dX, dY, iw, ih, delHov ? 1.0f : 0.7f);
            if (delHov && m_mouseClicked) {
                m_mouseClicked = false;
                m_data->RemoveTrackFromPlaylist(playlistIdxIfOwned, size_t(i));
                continue;
            }
        }

        // Row click -> play track!
        if (hov && m_mouseClicked) {
            m_mouseClicked = false;
            PlayTrackByIndex(tid, indices, i);
        }
    }
}

void SpotifyUI::DrawBottomBar(float bx, float by, float bw, float bh) {
    float aspect = m_winH / m_winW;
    drawRect(bx, by, bw, bh, 0x0E0E14FF);
    drawRect(bx, by, bw, bh, C_BAR_BG);

    // Left: Current Track Art + Title + Artist + Favorite + AddToPlaylist
    const Track* tr = m_data->GetTrack(m_currentTrackIdx);
    float pad = 0.014f;
    if (tr) {
        float artH = bh - 0.022f, artW = artH * aspect;
        int art = GetArtTex(tr->stationId);
        if (art >= 0) drawImage(art, bx + pad, by + 0.011f, artW, artH, 1.0f);
        float tx = bx + pad + artW + 0.010f;
        drawText(TruncUtf8(tr->title, 26).c_str(), tx, by + 0.022f, 0.0155f, C_WHITE, 0);
        drawText(TruncUtf8(tr->artist, 28).c_str(), tx, by + 0.045f, 0.0125f, C_TEXT_DIM, 0);
        drawText(tr->stationName.c_str(), tx, by + 0.066f, 0.011f, C_GREEN, 0);

        float bFavX = bx + bw * 0.255f, ih = 0.020f, iw = ih * aspect;
        float bFavY = by + (bh - ih) * 0.5f;
        bool isFav = m_data->IsFavorite(tr->key);
        bool fh = (m_modal == Modal::None) && Hit(m_curX, m_curY, bFavX - 0.004f, bFavY - 0.004f, iw + 0.008f, ih + 0.008f);
        int hTex = isFav ? m_txHeartOn : m_txHeart;
        if (hTex >= 0) drawImage(hTex, bFavX, bFavY, iw, ih, (isFav || fh) ? 1.0f : 0.7f);
        if (fh && m_mouseClicked) {
            m_mouseClicked = false;
            m_data->ToggleFavorite(tr->key);
        }

        float bPlX = bFavX + iw + 0.010f;
        bool ph = (m_modal == Modal::None) && Hit(m_curX, m_curY, bPlX - 0.004f, bFavY - 0.004f, iw + 0.008f, ih + 0.008f);
        if (m_txPlus >= 0) drawImage(m_txPlus, bPlX, bFavY, iw, ih, ph ? 1.0f : 0.75f);
        if (ph && m_mouseClicked) {
            m_mouseClicked = false;
            m_modal = Modal::AddToPlaylist;
            m_modalTrackKey = tr->key;
        }
    }

    // Center: Transport Controls + Interactive Seek Bar
    float cx = bx + bw * 0.50f;
    float btnY = by + 0.014f;
    float smH = 0.022f, smW = smH * aspect;
    float bigH = 0.038f, bigW = bigH * aspect;
    float gap = 0.022f;

    auto drawIconBtn = [&](float xCenter, float yCenter, float w, float h, int tex, bool clickActive) {
        float lx = xCenter - w * 0.5f, ty = yCenter - h * 0.5f;
        bool hov = (m_modal == Modal::None) && Hit(m_curX, m_curY, lx - 0.005f, ty - 0.005f, w + 0.010f, h + 0.010f);
        if (tex >= 0) drawImage(tex, lx, ty, w, h, hov ? 1.0f : 0.85f);
        return clickActive && hov && m_mouseClicked;
    };

    float midBtnY = btnY + bigH * 0.5f;
    // Play / Pause circle center
    float pLx = cx - bigW * 0.5f, pTy = btnY;
    bool pHov = (m_modal == Modal::None) && Hit(m_curX, m_curY, pLx, pTy, bigW, bigH);
    drawRect(pLx - 0.002f, pTy - 0.002f, bigW + 0.004f, bigH + 0.004f, pHov ? C_GREEN_HI : C_GREEN);
    int ppTex = m_audio->IsPlaying() ? m_txPause : m_txPlay;
    if (ppTex >= 0) drawImage(ppTex, pLx + bigW * 0.16f, pTy + bigH * 0.16f, bigW * 0.68f, bigH * 0.68f, 1.0f);
    if (pHov && m_mouseClicked) {
        m_mouseClicked = false;
        if (m_audio->IsActive()) {
            bool willPause = m_audio->IsPlaying();
            m_audio->TogglePause();
            TriggerMiniToast(willPause ? "Duraklatıldı" : "Devam Ediyor", willPause ? "Paused" : "Resumed");
        } else if (m_currentTrackIdx >= 0) {
            TryStartTrack(m_currentTrackIdx);
        }
    }

    // -10s / Prev / Shuffle on Left of Play
    if (drawIconBtn(cx - bigW * 0.5f - gap * 1.0f, midBtnY, smW, smH, m_txBack10, true)) {
        m_mouseClicked = false;
        m_audio->SeekDelta(-10.0);
        TriggerMiniToast("Geri Sarıldı (-10sn)", "Seek Back (-10s)");
    }
    if (drawIconBtn(cx - bigW * 0.5f - gap * 2.15f, midBtnY, smW, smH, m_txPrev, true)) {
        m_mouseClicked = false;
        AdvanceTrack(-1);
    }
    int shTex = m_data->Prefs().shuffle ? m_txShufOn : m_txShuf;
    if (drawIconBtn(cx - bigW * 0.5f - gap * 3.35f, midBtnY, smW, smH, shTex, true)) {
        m_mouseClicked = false;
        m_data->Prefs().shuffle = !m_data->Prefs().shuffle;
        m_data->SaveState();
    }

    // +10s / Next / Repeat on Right of Play
    if (drawIconBtn(cx + bigW * 0.5f + gap * 1.0f, midBtnY, smW, smH, m_txFwd10, true)) {
        m_mouseClicked = false;
        m_audio->SeekDelta(+10.0);
        TriggerMiniToast("İleri Sarıldı (+10sn)", "Seek Forward (+10s)");
    }
    if (drawIconBtn(cx + bigW * 0.5f + gap * 2.15f, midBtnY, smW, smH, m_txNext, true)) {
        m_mouseClicked = false;
        AdvanceTrack(+1);
    }
    int repTex = (m_data->Prefs().repeatMode == 0) ? m_txRep : (m_data->Prefs().repeatMode == 1 ? m_txRepOn : m_txRep1);
    if (drawIconBtn(cx + bigW * 0.5f + gap * 3.35f, midBtnY, smW, smH, repTex, true)) {
        m_mouseClicked = false;
        m_data->Prefs().repeatMode = (m_data->Prefs().repeatMode + 1) % 3;
        m_data->SaveState();
    }

    // Interactive Seek Bar
    double pos = m_audio->GetPositionSec();
    double dur = m_audio->GetDurationSec();
    if (dur <= 0.1 && tr) dur = tr->durationMs / 1000.0;
    float frac = (dur > 0.1) ? std::clamp(float(pos / dur), 0.0f, 1.0f) : 0.0f;

    float barW = bw * 0.36f;
    float barX = cx - barW * 0.5f;
    float barY = by + 0.074f;
    drawText(FmtSec(int(pos)).c_str(), barX - 0.008f, barY - 0.005f, 0.012f, C_TEXT_DIM, 2);
    drawText(FmtSec(int(dur)).c_str(), barX + barW + 0.008f, barY - 0.005f, 0.012f, C_TEXT_DIM, 0);

    bool skHov = (m_modal == Modal::None) && Hit(m_curX, m_curY, barX - 0.004f, barY - 0.012f, barW + 0.008f, 0.026f);
    if (skHov && m_mouseClicked) { m_draggingSeek = true; m_mouseClicked = false; }
    if (!m_mouseDown) m_draggingSeek = false;
    if (m_draggingSeek && dur > 0.5) {
        float nf = std::clamp((m_curX - barX) / barW, 0.0f, 1.0f);
        double oldPos = pos;
        frac = nf;
        double newPos = double(nf) * dur;
        m_audio->SeekTo(newPos);
        ULONGLONG nowMs = GetTickCount64();
        if (nowMs - m_lastSeekToastMs > 250) {
            m_lastSeekToastMs = nowMs;
            if (newPos >= oldPos) TriggerMiniToast("İleri Sarıldı", "Seek Forward");
            else TriggerMiniToast("Geri Sarıldı", "Seek Back");
        }
    }

    drawRect(barX, barY, barW, 0.005f, 0xFFFFFF2A);
    if (m_audio->IsLoading()) {
        float t = float((GetTickCount64() % 1000) / 1000.0);
        drawRect(barX + barW * t * 0.7f, barY, barW * 0.3f, 0.005f, C_GREEN_HI);
        drawText(Tr("Yükleniyor...", "Loading..."), cx, by + 0.088f, 0.0115f, C_GREEN_HI, 1);
    } else {
        drawRect(barX, barY, barW * frac, 0.005f, (skHov || m_draggingSeek) ? C_GREEN_HI : C_GREEN);
        if (skHov || m_draggingSeek) {
            float knH = 0.012f, knW = knH * aspect;
            drawRect(barX + barW * frac - knW * 0.5f, barY - 0.0035f, knW, knH, C_WHITE);
        }
    }

    // Right: Volume Slider + Close Hint
    float vIconX = bx + bw * 0.785f;
    float vh = 0.020f, vw = vh * aspect;
    float vIconY = by + 0.036f;
    bool vHov = (m_modal == Modal::None) && Hit(m_curX, m_curY, vIconX - 0.004f, vIconY - 0.004f, vw + 0.008f, vh + 0.008f);
    int vTex = m_audio->IsMuted() ? m_txMute : m_txVol;
    if (vTex >= 0) drawImage(vTex, vIconX, vIconY, vw, vh, vHov ? 1.0f : 0.85f);
    if (vHov && m_mouseClicked) {
        m_mouseClicked = false;
        m_data->Prefs().muted = !m_data->Prefs().muted;
        m_audio->SetMuted(m_data->Prefs().muted);
        m_data->SaveState();
        TriggerMiniToast(m_data->Prefs().muted ? "Ses Kapatıldı" : "Ses Açıldı",
                         m_data->Prefs().muted ? "Muted" : "Unmuted");
    }

    float vsX = vIconX + vw + 0.008f, vsW = 0.085f, vsY = vIconY + vh * 0.42f;
    bool vsHov = (m_modal == Modal::None) && Hit(m_curX, m_curY, vsX - 0.004f, vsY - 0.012f, vsW + 0.008f, 0.026f);
    if (vsHov && m_mouseClicked) { m_draggingVol = true; m_mouseClicked = false; }
    if (!m_mouseDown) m_draggingVol = false;
    if (m_draggingVol) {
        float nv = std::clamp((m_curX - vsX) / vsW, 0.0f, 1.0f);
        m_data->Prefs().volume = nv;
        m_data->Prefs().muted = false;
        m_audio->SetMuted(false);
        m_audio->SetVolume(nv);
        m_data->SaveState();
        ULONGLONG nowMs = GetTickCount64();
        if (nowMs - m_lastVolToastMs > 220) {
            m_lastVolToastMs = nowMs;
            char vbuf[32], vbufEn[32];
            snprintf(vbuf, sizeof(vbuf), "Ses %%%d", int(nv * 100.0f + 0.5f));
            snprintf(vbufEn, sizeof(vbufEn), "Volume %d%%", int(nv * 100.0f + 0.5f));
            TriggerMiniToast(vbuf, vbufEn);
        }
    }
    float vol = m_audio->IsMuted() ? 0.0f : m_audio->GetVolume();
    drawRect(vsX, vsY, vsW, 0.005f, 0xFFFFFF2A);
    drawRect(vsX, vsY, vsW * vol, 0.005f, (vsHov || m_draggingVol) ? C_GREEN_HI : C_WHITE);

    std::string hint = "[" + m_cfg.hotkeyLabel + " / ESC] " + Tr("Kapat", "Close");
    drawText(hint.c_str(), bx + bw - 0.016f, by + 0.072f, 0.012f, C_TEXT_MUTE, 2);
}

void SpotifyUI::DrawModal() {
    drawRect(0.0f, 0.0f, 1.0f, 1.0f, 0x0000009A);
    float mw = 0.34f, mh = (m_modal == Modal::AddToPlaylist) ? 0.44f : 0.24f;
    float mx = 0.5f - mw * 0.5f, my = 0.5f - mh * 0.5f;

    drawRect(mx, my, mw, mh, C_MODAL_BG);
    drawRect(mx, my, mw, 0.003f, C_GREEN);

    if (m_modal == Modal::NewPlaylist || m_modal == Modal::RenamePlaylist) {
        const char* hdr = (m_modal == Modal::NewPlaylist)
            ? Tr("Yeni Çalma Listesi / Albüm Oluştur", "Create New Playlist / Album")
            : Tr("Çalma Listesini Yeniden Adlandır", "Rename Playlist");
        drawText(hdr, mx + 0.018f, my + 0.022f, 0.018f, C_WHITE, 0);

        float ix = mx + 0.018f, iy = my + 0.075f, iw = mw - 0.036f, ih = 0.044f;
        drawRect(ix, iy, iw, ih, 0x262B33FF);
        drawRect(ix, iy + ih - 0.002f, iw, 0.002f, C_GREEN);
        std::string txt = m_modalInput + "|";
        drawText(txt.c_str(), ix + 0.012f, iy + 0.011f, 0.016f, C_WHITE, 0);

        float by = my + mh - 0.056f, bw = 0.095f, bh = 0.038f;
        float okX = mx + mw - 0.018f - bw, cnX = okX - bw - 0.010f;
        bool okH = Hit(m_curX, m_curY, okX, by, bw, bh);
        bool cnH = Hit(m_curX, m_curY, cnX, by, bw, bh);

        drawRect(cnX, by, bw, bh, cnH ? 0x3A4049FF : 0x282C33FF);
        drawText(Tr("İptal", "Cancel"), cnX + bw * 0.5f, by + 0.009f, 0.0145f, C_WHITE, 1);
        drawRect(okX, by, bw, bh, okH ? C_GREEN_HI : C_GREEN);
        drawText(Tr("Kaydet", "Save"), okX + bw * 0.5f, by + 0.009f, 0.0145f, 0x090A0CFF, 1);

        if (cnH && m_mouseClicked) { m_mouseClicked = false; m_modal = Modal::None; }
        else if (okH && m_mouseClicked) {
            m_mouseClicked = false;
            if (m_modal == Modal::NewPlaylist) {
                int created = m_data->CreatePlaylist(m_modalInput);
                if (created >= 0 && !m_modalTrackKey.empty()) {
                    m_data->ToggleTrackInPlaylist(created, m_modalTrackKey);
                    m_modalTrackKey.clear();
                } else if (created >= 0) {
                    m_detailPlaylistIdx = created;
                    m_tab = Tab::PlaylistDetail;
                }
            } else {
                m_data->RenamePlaylist(m_modalTargetPlIdx, m_modalInput);
            }
            m_modal = Modal::None;
        }
        return;
    }

    if (m_modal == Modal::AddToPlaylist) {
        drawText(Tr("Çalma Listesine / Albüme Ekle", "Add to Playlist / Album"), mx + 0.018f, my + 0.020f, 0.018f, C_WHITE, 0);

        float ny = my + 0.062f;
        float rowW = mw - 0.036f, rowH = 0.038f;
        bool newH = Hit(m_curX, m_curY, mx + 0.018f, ny, rowW, rowH);
        drawRect(mx + 0.018f, ny, rowW, rowH, newH ? 0x52204AF5 : C_BTN_GRN_D);
        drawText(Tr("+ Yeni Liste Oluştur ve Ekle", "+ Create New & Add"), mx + 0.030f, ny + 0.009f, 0.0145f, C_GREEN_HI, 0);
        if (newH && m_mouseClicked) {
            m_mouseClicked = false;
            m_modal = Modal::NewPlaylist;
            m_modalInput.clear();
            return;
        }

        ny += rowH + 0.010f;
        const auto& pls = m_data->Playlists();
        for (size_t i = 0; i < pls.size() && i < 6; ++i) {
            float ry = ny + float(i) * (rowH + 0.006f);
            bool has = m_data->PlaylistHasTrack(int(i), m_modalTrackKey);
            bool hov = Hit(m_curX, m_curY, mx + 0.018f, ry, rowW, rowH);
            drawRect(mx + 0.018f, ry, rowW, rowH, hov ? C_CARD_HOV : C_CARD);
            drawText(TruncUtf8(pls[i].name, 26).c_str(), mx + 0.030f, ry + 0.009f, 0.0145f, C_WHITE, 0);
            drawText(has ? Tr("Eklendi ✓", "Added ✓") : "+", mx + rowW + 0.006f, ry + 0.009f, 0.014f,
                     has ? C_GREEN_HI : C_TEXT_DIM, 2);
            if (hov && m_mouseClicked) {
                m_mouseClicked = false;
                m_data->ToggleTrackInPlaylist(int(i), m_modalTrackKey);
            }
        }

        float closeW = 0.090f, closeH = 0.034f;
        float closeX = mx + mw - 0.018f - closeW, closeY = my + mh - 0.048f;
        bool cHov = Hit(m_curX, m_curY, closeX, closeY, closeW, closeH);
        drawRect(closeX, closeY, closeW, closeH, cHov ? 0x3A4049FF : 0x282C33FF);
        drawText(Tr("Tamam", "Done"), closeX + closeW * 0.5f, closeY + 0.007f, 0.0145f, C_WHITE, 1);
        if (cHov && m_mouseClicked) {
            m_mouseClicked = false;
            m_modal = Modal::None;
        }
    }
}

}  // namespace kzmusic
