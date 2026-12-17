#pragma once
#include <windows.h>
#include <cstdint>
#include <mutex>
#include <string>
#include <vector>

namespace kzmusic {

struct LiveRadioStation {
    int index = 0;
    uint32_t hash = 0;
    std::string name;
};

struct GameState {
    bool gameReady = false;
    bool inVehicle = false;
    bool wearingHeadphones = false;
    bool phoneOpen = false;
    bool pauseMenuOpen = false;
    bool wheelHeld = false;
    bool speechActive = false;
    bool headphonesBusy = false;
    bool metaPedSupported = false;
    bool radioControlSupported = false;
    bool gameRadioSuppressed = false;
    bool phoneHomeKnown = false;
    bool phoneOnHomeScreen = true;
    int phoneAppCount = 14;
    int phoneFocusedIndex = -1;
    int liveRadioIdx = 255; // 255 = OFF
    uint32_t liveRadioHash = 0;
    int liveRadioCount = 0;
    std::string liveRadioName;
    bool canListen() const { return inVehicle || wearingHeadphones; }
};

class GameBridge {
public:
    void Initialize(const std::wstring& modRootDir);
    void Update();  // Called each script fiber frame

    const GameState& State() const { return m_state; }
    int WheelKeyVK() const { return m_wheelKeyVK; }
    bool WheelHasAltMouse3() const { return m_wheelMouse3; }

    void RequestToggleHeadphones();
    void SetEquippingVirtualFallback(bool on); // Only if build != 1.0.2.1
    std::string LastHeadphoneError() const { return m_hpErr; }

    // Live GTA VI radio integration (thread-safe requests processed on script fiber)
    void SetSpotifyPlaying(bool playing, bool autoResumeRadio);
    void RequestStepGameRadio(int delta);
    void RequestTuneGameRadioHash(uint32_t stationHash);
    void RequestToggleGameRadioMute();
    std::vector<LiveRadioStation> GetLiveRadioStations() const;

private:
    void LoadWheelBinding(const std::wstring& modRootDir);
    void StepHeadphoneTask();
    void UpdateRadioStateAndRequests();
    void RefreshLiveStations(bool force);

    GameState m_state{};
    std::wstring m_modRoot;
    int m_wheelKeyVK = VK_TAB;
    bool m_wheelMouse3 = true;
    bool m_virtualHpFallback = false;
    ULONGLONG m_lastMetaCheckMs = 0;
    bool m_hpOn = false;    // mod kulakligi takti mi (kendi durumu)
    bool m_hpAuto = false;  // radyo icin otomatik takildi mi
    ULONGLONG m_lastRadioPollMs = 0;
    ULONGLONG m_lastStationListMs = 0;
    int m_lastGameTimer = -1;
    ULONGLONG m_lastGameTimerMs = 0;

    // Async equip state machine (runs across script fiber frames without blocking render)
    int m_hpTask = 0; // 0=idle, 1=wait_resident
    uint8_t m_pendingKey[16] = {};
    ULONGLONG m_hpStartMs = 0;
    ULONGLONG m_hpRetryMs = 0;
    std::string m_hpErr;

    // Game radio state & thread-safe queue
    mutable std::mutex m_radioMtx;
    std::vector<LiveRadioStation> m_liveStations;
    bool m_spotifyPlaying = false;
    bool m_prevSpotifyPlaying = false;
    bool m_autoResumeRadio = true;
    bool m_radioSuppressedByUs = false;
    int m_savedRadioIdx = -1;
    uint32_t m_savedRadioHash = 0;
    int m_pendingRadioStep = 0;
    bool m_hasPendingRadioHash = false;
    uint32_t m_pendingRadioHash = 0;
    bool m_pendingRadioToggleMute = false;
};

}  // namespace kzmusic
