#include "../src/audio_engine.h"
#include "../src/user_data.h"
#include <cstdio>

int wmain() {
    kzmusic::UserData data;
    data.Initialize(L".\\assets");
    printf("UserData loaded tracks=%zu stations=%zu artists=%zu\n",
           data.Tracks().size(), data.Stations().size(), data.Artists().size());
    if (data.Tracks().size() < 200 || data.Stations().size() < 20) {
        printf("FAIL: catalog too small\n");
        return 1;
    }

    int pl = data.CreatePlaylist("Test Playlist");
    const auto& trs = data.Tracks();
    data.ToggleTrackInPlaylist(pl, trs[0].key);
    data.ToggleFavorite(trs[0].key);
    if (!data.IsFavorite(trs[0].key) || !data.PlaylistHasTrack(pl, trs[0].key)) {
        printf("FAIL: playlist/favorite state check\n");
        return 2;
    }
    data.DeletePlaylist(pl);
    data.ToggleFavorite(trs[0].key);

    // Test AudioEngine full Init -> Play custom/cache -> Seek -> Pause -> Shutdown
    kzmusic::AudioEngine eng;
    eng.Initialize(
        L".\\obj\\test_data",
        L"C:\\Games\\GTA6",
        L".\\tools\\vicerpf.exe");

    kzmusic::AudioRequest req;
    req.cacheKey = L"flash_fm__good_4_u.awc.opus";
    req.awcRpf = L"core.radiostation.flash_fm.rpf";
    req.awcName = L"good_4_u.awc";
    req.expectedDurationSec = 169.59;
    eng.SetVolume(0.05f); // quiet smoke test
    eng.Play(req, nullptr);

    for (int i = 0; i < 60 && !eng.IsPlaying(); ++i) Sleep(100);
    if (!eng.IsPlaying()) {
        printf("FAIL: did not start playing (err=%ls)\n", eng.GetLastError().c_str());
        return 3;
    }
    Sleep(300);
    printf("Started playing: dur=%.2f pos=%.2f level=%.4f\n", eng.GetDurationSec(), eng.GetPositionSec(), eng.GetLevel());

    eng.SeekTo(60.0);
    Sleep(350);
    double posAfterSeek = eng.GetPositionSec();
    printf("After SeekTo(60.0): pos=%.2f dur=%.2f level=%.4f\n", posAfterSeek, eng.GetDurationSec(), eng.GetLevel());
    if (posAfterSeek < 59.5 || posAfterSeek > 65.0) {
        printf("FAIL: seek position mismatch\n");
        return 4;
    }

    eng.Pause();
    Sleep(100);
    bool pausedOk = eng.IsPaused();
    eng.Shutdown();
    printf("Smoke test PASSED (pausedOk=%d)\n", pausedOk ? 1 : 0);
    return pausedOk ? 0 : 5;
}
