#pragma once
#include <windows.h>
#include <atomic>
#include <cstdint>
#include <string>
#include <vector>

namespace kzmusic {

struct AudioRequest {
    std::wstring cacheKey;   // e.g., L"flash_fm__good_4_u.opus"
    std::wstring awcRpf;     // e.g., L"core.radiostation.flash_fm.rpf"
    std::wstring awcName;    // e.g., L"good_4_u.awc"
    std::wstring customPath; // non-empty for CustomMusic files (.mp3/.wav/.m4a/.flac)
    double expectedDurationSec = 0.0;
};

class AudioEngine {
public:
    AudioEngine();
    ~AudioEngine();

    void Initialize(const std::wstring& modDataDir, const std::wstring& gameDir, const std::wstring& vicerpfExe);
    void Shutdown();

    bool Play(const AudioRequest& req, const AudioRequest* preloadNext = nullptr);
    void Preload(const AudioRequest& nextReq);
    void Stop();
    void Pause();
    void Resume();
    void TogglePause();

    void SeekTo(double seconds);
    void SeekDelta(double deltaSeconds);

    void SetVolume(float vol01);   // 0.0 .. 1.0
    void SetMuted(bool muted);
    void SetDucking(float duck01); // 0.25 during dialogue, 1.0 normal, 0.0 auto-muted
    void NotifyScriptTick() { m_lastTickMs.store(GetTickCount64(), std::memory_order_relaxed); }

    bool IsPlaying() const { return m_active.load() && !m_paused.load(); }
    bool IsPaused() const { return m_active.load() && m_paused.load(); }
    bool IsActive() const { return m_active.load(); }
    bool IsLoading() const { return m_loading.load(); }
    bool ConsumeFinishedFlag() { return m_finished.exchange(false); }

    double GetPositionSec() const { return m_posSec.load(); }
    double GetDurationSec() const { return m_durSec.load(); }
    float GetVolume() const { return m_userVol.load(); }
    bool IsMuted() const { return m_muted.load(); }
    float GetLevel() const { return m_level.load(); }
    std::wstring GetLastError() const;

private:
    struct Impl;
    Impl* m_impl = nullptr;

    std::atomic<bool> m_active{false};
    std::atomic<bool> m_paused{false};
    std::atomic<bool> m_loading{false};
    std::atomic<bool> m_finished{false};
    std::atomic<bool> m_muted{false};
    std::atomic<float> m_userVol{0.75f};
    std::atomic<float> m_duck{1.0f};
    std::atomic<float> m_level{0.0f};
    std::atomic<double> m_posSec{0.0};
    std::atomic<double> m_durSec{0.0};
    std::atomic<ULONGLONG> m_lastTickMs{0};
};

}  // namespace kzmusic
