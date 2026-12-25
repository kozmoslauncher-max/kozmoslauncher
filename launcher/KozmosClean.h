// KozmosClean.h - Kayitlara (data\) dokunmadan eski/cakisan dosya, proxy DLL, shader
// ve user.ps1 artiklarini guvenli karantinaya alir ve MFG acilis penceresini susturur.
#pragma once
#include <windows.h>
#include <string>
#include <vector>

namespace kzcln {

struct Report {
    int quarantined = 0;
    bool userPs1Cleaned = false;
    bool mfgSilenced = false;
    std::wstring backupDir;
};

inline bool Exists(const std::wstring& p) {
    return GetFileAttributesW(p.c_str()) != INVALID_FILE_ATTRIBUTES;
}
inline bool IsDir(const std::wstring& p) {
    DWORD a = GetFileAttributesW(p.c_str());
    return a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_DIRECTORY);
}
inline std::wstring Parent(const std::wstring& p) {
    size_t i = p.find_last_of(L"\\/");
    return i == std::wstring::npos ? L"" : p.substr(0, i);
}
inline void MkDirs(const std::wstring& p) {
    if (p.empty() || IsDir(p)) return;
    MkDirs(Parent(p));
    CreateDirectoryW(p.c_str(), nullptr);
}

inline const wchar_t* const kConflictRels[] = {
    L"vodka\\dxgi.dll",
    L"vodka\\version.dll",
    L"vodka\\d3d12.dll",
    L"vodka\\dlssg_sm86.dll",
    L"vodka\\dlssg_sm86.ini",
    L"vodka\\dlssg_sm86",
    L"vodka\\OptiScaler.ini",
    L"vodka\\nvngx.ini",
    L"vodka\\vodka-launcher.exe",
    L"vodka\\vodka.exe.tr.json",
    L"dxgi.dll",
    L"version.dll",
    L"OptiScaler.ini",
    L"mods\\Kerosene.asi",
    L"mods\\KozmosF4.asi",
    L"mods\\KozmosPolice.asi",
};

inline bool HasConflicts(const std::wstring& base) {
    if (base.size() < 4) return false;
    for (const wchar_t* rel : kConflictRels) {
        if (Exists(base + L"\\" + rel)) return true;
    }
    return false;
}

inline std::string ReadSmallIni(const std::wstring& p) {
    std::string cur;
    HANDLE hr = CreateFileW(p.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, 0, nullptr);
    if (hr != INVALID_HANDLE_VALUE) {
        char buf[4096];
        DWORD rd = 0;
        while (ReadFile(hr, buf, sizeof(buf), &rd, nullptr) && rd) {
            cur.append(buf, rd);
            if (cur.size() > 65536) break;
        }
        CloseHandle(hr);
    }
    return cur;
}

inline bool WriteSmallIni(const std::wstring& p, const std::string& out) {
    HANDLE hw = CreateFileW(p.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (hw == INVALID_HANDLE_VALUE) return false;
    DWORD wr = 0;
    BOOL ok = WriteFile(hw, out.data(), (DWORD)out.size(), &wr, nullptr);
    CloseHandle(hw);
    return ok && wr == out.size();
}

inline bool EnsureIniKV(std::string& cur, const char* sec, const char* keyEq, const char* keyVal) {
    if (cur.find(keyVal) != std::string::npos) {
        size_t pos = cur.find(keyVal);
        size_t next = pos + strlen(keyVal);
        if ((pos == 0 || cur[pos - 1] == '\n' || cur[pos - 1] == '\r') &&
            (next == cur.size() || cur[next] == '\r' || cur[next] == '\n'))
            return false;
    }
    size_t pos = cur.find(keyEq);
    if (pos != std::string::npos) {
        size_t eol = cur.find_first_of("\r\n", pos);
        cur.replace(pos, (eol == std::string::npos ? cur.size() : eol) - pos, keyVal);
        return true;
    }
    size_t sp = cur.find(sec);
    if (sp != std::string::npos) {
        size_t eol = cur.find('\n', sp);
        if (eol != std::string::npos) cur.insert(eol + 1, std::string(keyVal) + "\r\n");
        else cur += std::string("\r\n") + keyVal + "\r\n";
    } else {
        if (!cur.empty() && cur.back() != '\n') cur += "\r\n";
        cur += std::string(sec) + "\r\n" + keyVal + "\r\n";
    }
    return true;
}

inline bool SilenceMfgPopup(const std::wstring& base) {
    if (base.size() < 4) return false;
    std::wstring vodkaDir = base + L"\\vodka";
    if (!IsDir(vodkaDir)) return false;
    bool changed = false;
    {
        std::wstring ini = vodkaDir + L"\\RTX40MFG-UI.ini";
        std::string cur = ReadSmallIni(ini);
        bool c1 = EnsureIniKV(cur, "[Overlay]", "FirstLaunchMenuShown=", "FirstLaunchMenuShown=1");
        bool c2 = EnsureIniKV(cur, "[Overlay]", "ToggleKey=", "ToggleKey=135");
        if ((c1 || c2) && WriteSmallIni(ini, cur)) changed = true;
    }
    {
        std::wstring ini = vodkaDir + L"\\RTXMFG-UI.ini";
        std::string cur = ReadSmallIni(ini);
        if (EnsureIniKV(cur, "[RTXMFG]", "FollowGameMode=", "FollowGameMode=1") && WriteSmallIni(ini, cur)) changed = true;
    }
    {
        std::wstring js = vodkaDir + L"\\RTXMFG-Universal.json";
        if (Exists(js)) {
            std::string cur = ReadSmallIni(js);
            if (cur.find("\"followGame\":false") != std::string::npos || cur.find("\"mode\":\"fixed\"") != std::string::npos) {
                std::string clean = "{\"followGame\":true,\"mode\":\"game\",\"multiplier\":0,\"dynamicTargetFrameRate\":0,\"dlssgPreset\":0,\"dlssgDefaults\":1,\"vsyncMode\":0,\"reflexFrameLimitFps\":0,\"generatedOnlyDebug\":false,\"intervalLogging\":false,\"version\":13}";
                if (WriteSmallIni(js, clean)) changed = true;
            }
        }
    }
    return changed;
}

inline void DeleteDirContentsSafe(const std::wstring& dir, int depth = 0) {
    if (depth > 8 || dir.size() < 6) return;
    DWORD a = GetFileAttributesW(dir.c_str());
    if (a == INVALID_FILE_ATTRIBUTES || !(a & FILE_ATTRIBUTE_DIRECTORY) || (a & FILE_ATTRIBUTE_REPARSE_POINT)) return;
    WIN32_FIND_DATAW fd{};
    HANDLE h = FindFirstFileW((dir + L"\\*").c_str(), &fd);
    if (h == INVALID_HANDLE_VALUE) return;
    do {
        if (!wcscmp(fd.cFileName, L".") || !wcscmp(fd.cFileName, L"..")) continue;
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) continue;
        std::wstring p = dir + L"\\" + fd.cFileName;
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
            DeleteDirContentsSafe(p, depth + 1);
            RemoveDirectoryW(p.c_str());
        } else {
            if (fd.dwFileAttributes & FILE_ATTRIBUTE_READONLY) SetFileAttributesW(p.c_str(), FILE_ATTRIBUTE_NORMAL);
            DeleteFileW(p.c_str());
        }
    } while (FindNextFileW(h, &fd));
    FindClose(h);
}

inline void WipeStaleShaders(const std::wstring& base) {
    if (base.size() < 4) return;
    DeleteDirContentsSafe(base + L"\\vodka\\shader-replace", 0);
}

inline bool NeedsStageCopy(const std::wstring& src, const std::wstring& dst) {
    WIN32_FILE_ATTRIBUTE_DATA sa{}, da{};
    if (!GetFileAttributesExW(src.c_str(), GetFileExInfoStandard, &sa)) return false;
    if (!GetFileAttributesExW(dst.c_str(), GetFileExInfoStandard, &da)) return true;
    if (sa.nFileSizeHigh != da.nFileSizeHigh || sa.nFileSizeLow != da.nFileSizeLow) return true;
    return CompareFileTime(&sa.ftLastWriteTime, &da.ftLastWriteTime) > 0;
}

inline bool FileSizeMatches(const std::wstring& a, const std::wstring& b) {
    WIN32_FILE_ATTRIBUTE_DATA sa{}, sb{};
    if (!GetFileAttributesExW(a.c_str(), GetFileExInfoStandard, &sa)) return false;
    if (!GetFileAttributesExW(b.c_str(), GetFileExInfoStandard, &sb)) return false;
    return sa.nFileSizeHigh == sb.nFileSizeHigh && sa.nFileSizeLow == sb.nFileSizeLow;
}

inline void SyncStagedDir(const std::wstring& srcDir, const std::wstring& dstDir, const wchar_t* pattern) {
    if (!IsDir(srcDir)) return;
    MkDirs(dstDir);
    WIN32_FIND_DATAW fd{};
    HANDLE h = FindFirstFileW((srcDir + L"\\" + pattern).c_str(), &fd);
    if (h == INVALID_HANDLE_VALUE) return;
    do {
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue;
        std::wstring s = srcDir + L"\\" + fd.cFileName;
        std::wstring d = dstDir + L"\\" + fd.cFileName;
        if (NeedsStageCopy(s, d)) CopyFileW(s.c_str(), d.c_str(), FALSE);
    } while (FindNextFileW(h, &fd));
    FindClose(h);
}

inline void SyncStagedTools(const std::wstring& base) {
    if (base.size() < 4) return;
    std::wstring toolsDir = base + L"\\kozmos\\tools";
    if (!IsDir(toolsDir)) return;
    std::wstring modsDir = base + L"\\mods";
    bool onlineActive = Exists(modsDir + L"\\sixm.dll");

    // Online istemci dosyalari
    SyncStagedDir(toolsDir + L"\\online_client", base + L"\\kozmos\\online\\client", L"*");
    // KozmosKeys / KozmosCoop UI gorselleri
    SyncStagedDir(toolsDir + L"\\ui_keys", modsDir + L"\\KozmosKeys\\ui", L"*.png");
    SyncStagedDir(toolsDir + L"\\ui_coop", modsDir + L"\\KozmosCoop\\ui", L"*.png");
    // MFG dosyalari
    {
        std::wstring mfgSrc = toolsDir + L"\\mfg";
        if (IsDir(mfgSrc)) {
            std::wstring sDll = mfgSrc + L"\\MFGUnlocker.dll";
            std::wstring dDll = base + L"\\vodka\\mfg\\MFGUnlocker.dll";
            if (Exists(sDll) && NeedsStageCopy(sDll, dDll)) { MkDirs(Parent(dDll)); CopyFileW(sDll.c_str(), dDll.c_str(), FALSE); }
            std::wstring sIni = mfgSrc + L"\\RTX40MFG-UI.ini";
            std::wstring dIni = base + L"\\vodka\\RTX40MFG-UI.ini";
            if (Exists(sIni) && NeedsStageCopy(sIni, dIni)) { MkDirs(Parent(dIni)); CopyFileW(sIni.c_str(), dIni.c_str(), FALSE); }
        }
    }
    // Kozmos Menu temasi
    {
        std::wstring sTheme = toolsDir + L"\\menu_theme\\kozmos_theme.cfg";
        std::wstring dTheme = modsDir + L"\\KozmosMenu\\themes\\kozmos.ini";
        if (Exists(sTheme) && NeedsStageCopy(sTheme, dTheme)) { MkDirs(Parent(dTheme)); CopyFileW(sTheme.c_str(), dTheme.c_str(), FALSE); }
    }
    // KozmosRpfMods.dll (aktif online oturumunda dokunma)
    if (!onlineActive) {
        std::wstring sRpf = toolsDir + L"\\rpf_bridge\\rpf_bridge.dll";
        if (Exists(sRpf)) {
            std::wstring on = modsDir + L"\\KozmosRpfMods.dll", off = on + L".off", hold = on + L".online_hold";
            if (Exists(hold) && !FileSizeMatches(sRpf, hold)) DeleteFileW(hold.c_str());
            std::wstring target = (!Exists(on) && Exists(off)) ? off : on;
            if (NeedsStageCopy(sRpf, target)) { MkDirs(Parent(target)); CopyFileW(sRpf.c_str(), target.c_str(), FALSE); }
        }
    }
}

inline void SyncStagedPolisMod(const std::wstring& base) {
    if (base.size() < 4) return;
    std::wstring modsDir = base + L"\\mods";
    bool onlineActive = Exists(modsDir + L"\\sixm.dll");
    std::wstring stageDir = base + L"\\kozmos\\tools\\polis";
    if (IsDir(stageDir)) {
        MkDirs(modsDir);
        if (!onlineActive) {
            std::wstring src = stageDir + L"\\Florinida FR.dll";
            if (Exists(src)) {
                std::wstring on = modsDir + L"\\Florinida FR.dll", off = on + L".off", hold = on + L".online_hold";
                if (Exists(hold) && !FileSizeMatches(src, hold)) DeleteFileW(hold.c_str());
                if (!Exists(on) && Exists(off)) MoveFileExW(off.c_str(), on.c_str(), MOVEFILE_REPLACE_EXISTING);
                if (NeedsStageCopy(src, on)) CopyFileW(src.c_str(), on.c_str(), FALSE);
            }
        }
        const bool policeOn = GetPrivateProfileIntW(L"Mods", L"police", 0, (base + L"\\kozmos\\state\\mod-toggles.ini").c_str()) != 0;
        const wchar_t* const sharedFiles[] = {
            L"FlorinidaHud.renderer",
            L"Florinida FR-station.ini",
            L"Florinida FR-streets.ini",
        };
        for (const wchar_t* fn : sharedFiles) {
            std::wstring src = stageDir + L"\\" + fn;
            std::wstring dst = modsDir + L"\\" + fn;
            if (NeedsStageCopy(src, dst)) CopyFileW(src.c_str(), dst.c_str(), FALSE);
        }
        if (!onlineActive) {
            std::wstring srcVb = stageDir + L"\\VIbrantFR.asi";
            std::wstring vbOn = modsDir + L"\\VIbrantFR.asi", vbOff = vbOn + L".off";
            if (policeOn) {
                if (!Exists(vbOn) && Exists(vbOff)) MoveFileExW(vbOff.c_str(), vbOn.c_str(), MOVEFILE_REPLACE_EXISTING);
                if (Exists(srcVb) && NeedsStageCopy(srcVb, vbOn)) CopyFileW(srcVb.c_str(), vbOn.c_str(), FALSE);
            } else {
                if (Exists(vbOn)) MoveFileExW(vbOn.c_str(), vbOff.c_str(), MOVEFILE_REPLACE_EXISTING);
            }
        }
        {
            std::wstring srcIni = stageDir + L"\\Florinida FR.ini";
            std::wstring dstIni = modsDir + L"\\Florinida FR.ini";
            if (Exists(srcIni) && !Exists(dstIni)) CopyFileW(srcIni.c_str(), dstIni.c_str(), TRUE);
        }
    }
    SyncStagedTools(base);
}

inline bool SanitizeUserPs1(const std::wstring& base) {
    std::wstring p = base + L"\\user.ps1";
    HANDLE hr = CreateFileW(p.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, 0, nullptr);
    if (hr == INVALID_HANDLE_VALUE) return false;
    std::string raw;
    char buf[4096];
    DWORD rd = 0;
    while (ReadFile(hr, buf, sizeof(buf), &rd, nullptr) && rd) {
        raw.append(buf, rd);
        if (raw.size() > 262144) break;
    }
    CloseHandle(hr);
    if (raw.empty()) return false;

    std::string out;
    bool changed = false;
    size_t a = 0;
    while (a < raw.size()) {
        size_t b = raw.find('\n', a);
        std::string line = raw.substr(a, b == std::string::npos ? std::string::npos : b - a);
        std::string bare = line;
        while (!bare.empty() && bare.back() == '\r') bare.pop_back();
        bool drop =
            (bare.find("LARP_ASYNC_COMPUTE") != std::string::npos && bare.find("'0'") != std::string::npos) ||
            (bare.find("LARP_SEND_AS_PREPARED") != std::string::npos && bare.find("'0'") != std::string::npos) ||
            (bare.find("LARP_KEPT_MIPS_MB") != std::string::npos && bare.find("'2048'") != std::string::npos) ||
            bare.find("Remove-Item Env:LARP_MFG_UNLOCKER") != std::string::npos;
        if (drop) {
            changed = true;
        } else {
            out += bare;
            if (b != std::string::npos) out += "\r\n";
        }
        if (b == std::string::npos) break;
        a = b + 1;
    }
    if (!changed) return false;
    std::wstring tmp = p + L".kztmp";
    HANDLE hw = CreateFileW(tmp.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (hw == INVALID_HANDLE_VALUE) return false;
    DWORD wr = 0;
    BOOL ok = out.empty() ? TRUE : WriteFile(hw, out.data(), (DWORD)out.size(), &wr, nullptr);
    CloseHandle(hw);
    if (!ok || wr != out.size()) { DeleteFileW(tmp.c_str()); return false; }
    if (!MoveFileExW(tmp.c_str(), p.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
        DeleteFileW(tmp.c_str());
        return false;
    }
    return true;
}

inline Report CleanConflicts(const std::wstring& base) {
    Report r;
    if (base.size() < 4) return r;
    SYSTEMTIME st{};
    GetLocalTime(&st);
    wchar_t stamp[32];
    swprintf(stamp, 32, L"%04u%02u%02u-%02u%02u%02u", st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond);
    std::wstring bdir = base + L"\\kozmos\\yedek\\cakisan-dosyalar\\" + stamp;
    for (const wchar_t* rel : kConflictRels) {
        std::wstring src = base + L"\\" + rel;
        if (!Exists(src)) continue;
        std::wstring dst = bdir + L"\\" + rel;
        MkDirs(Parent(dst));
        if (MoveFileExW(src.c_str(), dst.c_str(), MOVEFILE_REPLACE_EXISTING)) {
            r.quarantined++;
            r.backupDir = bdir;
        }
    }
    r.userPs1Cleaned = SanitizeUserPs1(base);
    r.mfgSilenced = SilenceMfgPopup(base);
    SyncStagedPolisMod(base);
    return r;
}

}  // namespace kzcln
