#pragma once
#include <windows.h>
#include <cstdint>
#include <string>
#include <vector>

#include "audio_engine.h"
#include "game_bridge.h"
#include "user_data.h"

namespace kzmusic {

struct UiConfig {
    int hotkeyVK = VK_HOME;
    std::string hotkeyLabel = "Home";
    std::string lang = "tr"; // "tr" or "en"
    bool autoResume = true;
    bool autoResumeRadio = true;
    float phoneIconX = 0.0f; // 0 = auto dynamic 4x4 phone grid slot
    float phoneIconY = 0.0f;
    float phoneIconScale = 1.0f;
};

class SpotifyUI {
public:
    void Initialize(const std::wstring& modRootDir, UserData* data, AudioEngine* audio, GameBridge* bridge, const UiConfig& cfg);
    void Shutdown();

    bool IsOpen() const { return m_open; }
    void SetOpen(bool open);
    void ToggleOpen();

    void OnKeyEvent(DWORD key, BYTE scanCode, BOOL wasDown, BOOL isUp);
    void HotkeyPressed();
    void PollHotkey();
    void TickAndDraw();

    void PlayTrackByIndex(int trackIdx, const std::vector<int>& queue, int queuePos);
    void AdvanceTrack(int delta); // +1 next, -1 prev

private:
    enum class Tab { Home = 0, Albums, Artists, AllTracks, Favorites, MyMusic, PlaylistDetail, AlbumDetail, ArtistDetail };
    enum class Modal { None = 0, NewPlaylist, RenamePlaylist, AddToPlaylist };

    void InstallMouseHook();
    void UninstallMouseHook();
    void LoadTextures();
    int GetArtTex(const std::string& stationId);
    const char* Tr(const char* trStr, const char* enStr) const;
    void TriggerMiniToast(const char* actionTr, const char* actionEn, const std::string& customTitle = "", const std::string& customSub = "");
    void ComputePhoneSlotRect(const GameState& st, float& cx, float& cy, float& szW, float& szH) const;

    void HandleTriggersAndInput();
    void DrawPhoneIconOverlay();
    void DrawRadioWheelSlot();
    void DrawMiniPlayer();
    void DrawFullPlayer();
    void DrawSidebar(float sx, float sy, float sw, float sh);
    void DrawMainContent(float mx, float my, float mw, float mh);
    void DrawTrackTable(float x, float y, float w, float h, const std::vector<int>& indices, int playlistIdxIfOwned);
    void DrawBottomBar(float bx, float by, float bw, float bh);
    void DrawModal();

    void BuildQueueAndPlay(const std::vector<int>& indices, int posInQueue, bool forceShuffle = false);
    void EnforceListeningRule();
    bool TryStartTrack(int trackIdx);

    std::wstring m_modRoot;
    UserData* m_data = nullptr;
    AudioEngine* m_audio = nullptr;
    GameBridge* m_bridge = nullptr;
    UiConfig m_cfg{};

    bool m_open = false;

    ULONGLONG m_lastToggleMs = 0;

    bool m_hotkeyWasDown = false;
    bool m_texLoaded = false;
    Tab m_tab = Tab::Home;
    Modal m_modal = Modal::None;
    int m_detailStationIdx = -1;
    int m_detailArtistIdx = -1;
    int m_detailPlaylistIdx = -1;
    int m_modalTargetPlIdx = -1;
    std::string m_modalTrackKey;
    std::string m_modalInput;
    std::string m_searchText;
    bool m_searchActive = false;

    float m_scrollY = 0.0f;
    float m_sideScrollY = 0.0f;

    // Active queue
    std::vector<int> m_queue;
    int m_queuePos = -1;
    int m_currentTrackIdx = -1;
    bool m_autoPausedOutOfCar = false;
    bool m_pausedByGamePause = false;
    int m_pendingPlayAfterHpIdx = -1;
    bool m_prevCanListen = false;
    bool m_wheelSpotifySelected = false;
    int m_wheelScrollAccum = 0;
    bool m_phoneSpotifyFocused = false;

    // Event-driven auto-fade mini-player toast
    bool m_toastVisible = false;
    ULONGLONG m_toastStartMs = 0;
    ULONGLONG m_toastHoldUntilMs = 0;
    std::string m_toastAction;
    std::string m_toastCustomTitle;
    std::string m_toastCustomSub;
    ULONGLONG m_lastSeekToastMs = 0;
    ULONGLONG m_lastVolToastMs = 0;
    int m_lastRadioToastIdx = -2;
    bool m_pendingRadioToast = false;
    bool m_phoneHintShownOnce = false;
    bool m_prevPhoneOpen = false;
    ULONGLONG m_phoneHintEndMs = 0;

    // UI textures
    int m_txLogo = -1, m_txLogoGlow = -1, m_txPhoneApp = -1, m_txPhoneAppFocus = -1;
    int m_txPanel = -1, m_txCard = -1, m_txCardHov = -1, m_txPillG = -1, m_txPillD = -1;
    int m_txPlay = -1, m_txPlayW = -1, m_txPause = -1, m_txPrev = -1, m_txNext = -1;
    int m_txBack10 = -1, m_txFwd10 = -1, m_txShuf = -1, m_txShufOn = -1;
    int m_txRep = -1, m_txRepOn = -1, m_txRep1 = -1;
    int m_txHeart = -1, m_txHeartOn = -1, m_txPlus = -1, m_txTrash = -1;
    int m_txSearch = -1, m_txHome = -1, m_txAlbum = -1, m_txArtist = -1, m_txMusic = -1, m_txPlaylist = -1;
    int m_txCar = -1, m_txHp = -1, m_txHpOff = -1, m_txVol = -1, m_txMute = -1, m_txCursor = -1;
    std::unordered_map<std::string, int> m_artTex;

    // Cached filtered views
    std::vector<int> m_cachedSearchIndices;
    std::string m_cachedSearchQuery;
    std::vector<int> m_cachedArtistIndices;
    std::string m_cachedArtistQuery;

    // Game window dims & input frame state
    float m_winW = 1920.0f, m_winH = 1080.0f;
    float m_curX = 0.5f, m_curY = 0.5f;
    bool m_mouseDown = false;
    bool m_mouseClicked = false;
    bool m_mouseRightClicked = false;
    int m_wheelTicks = 0;
    bool m_draggingSeek = false;
    bool m_draggingVol = false;
    ULONGLONG m_statusMsgUntil = 0;
    std::string m_statusMsg;
};

}  // namespace kzmusic
