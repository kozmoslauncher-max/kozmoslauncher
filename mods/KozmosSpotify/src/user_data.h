#pragma once
#include <windows.h>
#include <shlobj.h>
#include <shlwapi.h>
#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstring>
#include <map>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace kzmusic {

inline bool GameInViewSafe() {
    using FnGameInView = BOOL (*)();
    static FnGameInView fn = nullptr;
    static bool lookedUp = false;
    if (!lookedUp) {
        lookedUp = true;
        HMODULE vh = GetModuleHandleW(L"ViceHook.dll");
        if (vh) fn = reinterpret_cast<FnGameInView>(GetProcAddress(vh, "gameInView"));
    }
    if (fn) return fn() != FALSE;
    HWND fg = GetForegroundWindow();
    if (!fg) return false;
    DWORD pid = 0;
    GetWindowThreadProcessId(fg, &pid);
    return pid == GetCurrentProcessId();
}

struct Track {
    int index = 0;            // 0-based index into m_tracks
    std::string key;          // stable unique key: "station_id|awc_name" or "custom|filename"
    std::string stationId;    // e.g. "flash_fm" or "art_custom"
    std::string stationName;  // e.g. "Flash FM"
    std::string genre;
    std::string title;
    std::string artist;
    int durationMs = 180000;
    std::string awcRpf;
    std::string awcName;
    std::wstring customPath;  // non-empty for CustomMusic files
};

struct StationGroup {
    std::string stationId;
    std::string stationName;
    std::string genre;
    std::vector<int> trackIndices;
    int64_t totalMs = 0;
};

struct ArtistGroup {
    std::string name;
    std::vector<int> trackIndices;
};

struct Playlist {
    std::string id;
    std::string name;
    std::vector<std::string> trackKeys;
};

struct UserPrefs {
    float volume = 0.75f;
    bool muted = false;
    bool shuffle = false;
    int repeatMode = 0; // 0=off, 1=all, 2=one
    std::string lastTrackKey;
    std::vector<std::string> recentKeys;
};

inline std::wstring Utf8ToWide(const std::string& s) {
    if (s.empty()) return L"";
    int n = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), int(s.size()), nullptr, 0);
    if (n <= 0) return L"";
    std::wstring out(n, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.c_str(), int(s.size()), &out[0], n);
    return out;
}

inline std::string WideToUtf8(const std::wstring& w) {
    if (w.empty()) return "";
    int n = WideCharToMultiByte(CP_UTF8, 0, w.c_str(), int(w.size()), nullptr, 0, nullptr, nullptr);
    if (n <= 0) return "";
    std::string out(n, '\0');
    WideCharToMultiByte(CP_UTF8, 0, w.c_str(), int(w.size()), &out[0], n, nullptr, nullptr);
    return out;
}

inline std::string ToLowerAsciiTr(const std::string& s) {
    std::string out;
    out.reserve(s.size());
    for (size_t i = 0; i < s.size(); ++i) {
        unsigned char c = static_cast<unsigned char>(s[i]);
        if (c < 0x80) {
            out.push_back(char(tolower(c)));
        } else if (i + 1 < s.size()) {
            unsigned char c2 = static_cast<unsigned char>(s[i + 1]);
            // Fold common Turkish UTF-8 sequences to ASCII for effortless search
            if (c == 0xC4 && (c2 == 0xB0 || c2 == 0xB1)) { out.push_back('i'); ++i; continue; }
            if (c == 0xC4 && (c2 == 0x9E || c2 == 0x9F)) { out.push_back('g'); ++i; continue; }
            if (c == 0xC5 && (c2 == 0x9E || c2 == 0x9F)) { out.push_back('s'); ++i; continue; }
            if (c == 0xC3 && (c2 == 0x87 || c2 == 0xA7)) { out.push_back('c'); ++i; continue; }
            if (c == 0xC3 && (c2 == 0x96 || c2 == 0xB6)) { out.push_back('o'); ++i; continue; }
            if (c == 0xC3 && (c2 == 0x9C || c2 == 0xBC)) { out.push_back('u'); ++i; continue; }
            out.push_back(char(c));
        }
    }
    return out;
}

inline std::string EscapeJson(const std::string& s) {
    std::string out;
    out.reserve(s.size() + 8);
    for (unsigned char c : s) {
        if (c == '"') out += "\\\"";
        else if (c == '\\') out += "\\\\";
        else if (c == '\n') out += "\\n";
        else if (c == '\r') out += "\\r";
        else if (c == '\t') out += "\\t";
        else if (c < 0x20) continue;
        else out.push_back(char(c));
    }
    return out;
}

inline bool ReadWholeFileUtf8(const std::wstring& path, std::string& out) {
    out.clear();
    FILE* f = _wfsopen(path.c_str(), L"rb", _SH_DENYNO);
    if (!f) return false;
    _fseeki64(f, 0, SEEK_END);
    __int64 sz = _ftelli64(f);
    _fseeki64(f, 0, SEEK_SET);
    if (sz > 0 && sz < 64 * 1024 * 1024) {
        out.resize(size_t(sz));
        size_t got = fread(&out[0], 1, out.size(), f);
        out.resize(got);
    }
    fclose(f);
    if (out.size() >= 3 && (unsigned char)out[0] == 0xEF && (unsigned char)out[1] == 0xBB && (unsigned char)out[2] == 0xBF) {
        out.erase(0, 3);
    }
    return !out.empty();
}

inline bool WriteAtomicUtf8(const std::wstring& path, const std::string& data) {
    std::wstring tmp = path + L".tmp";
    FILE* f = _wfsopen(tmp.c_str(), L"wb", _SH_DENYNO);
    if (!f) return false;
    size_t wr = fwrite(data.data(), 1, data.size(), f);
    fclose(f);
    if (wr != data.size()) {
        DeleteFileW(tmp.c_str());
        return false;
    }
    return MoveFileExW(tmp.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING) != FALSE;
}

inline std::vector<std::string> ParseJsonStringArray(const std::string& json, size_t startPos, size_t endPos) {
    std::vector<std::string> res;
    size_t i = startPos;
    while (i < endPos) {
        if (json[i] == '"') {
            ++i;
            std::string cur;
            while (i < endPos && json[i] != '"') {
                if (json[i] == '\\' && i + 1 < endPos) {
                    char nx = json[++i];
                    if (nx == 'n') cur.push_back('\n');
                    else if (nx == 'r') cur.push_back('\r');
                    else if (nx == 't') cur.push_back('\t');
                    else cur.push_back(nx);
                } else {
                    cur.push_back(json[i]);
                }
                ++i;
            }
            res.push_back(std::move(cur));
            if (i < endPos) ++i;
        } else {
            ++i;
        }
    }
    return res;
}

inline bool ExtractJsonStringField(const std::string& obj, const char* key, std::string& out) {
    std::string pat = std::string("\"") + key + "\"";
    size_t k = obj.find(pat);
    if (k == std::string::npos) return false;
    size_t col = obj.find(':', k + pat.size());
    if (col == std::string::npos) return false;
    size_t q1 = obj.find('"', col + 1);
    if (q1 == std::string::npos) return false;
    std::vector<std::string> arr = ParseJsonStringArray(obj, q1, obj.size());
    if (arr.empty()) return false;
    out = arr[0];
    return true;
}

class UserData {
public:
    void Initialize(const std::wstring& modRootDir) {
        m_modRoot = modRootDir;
        m_userDir = modRootDir + L"\\user";
        SHCreateDirectoryExW(nullptr, m_userDir.c_str(), nullptr);
        SHCreateDirectoryExW(nullptr, (modRootDir + L"\\CustomMusic").c_str(), nullptr);
        LoadCatalog();
        LoadFavorites();
        LoadPlaylists();
        LoadState();
    }

    const std::wstring& ModRoot() const { return m_modRoot; }
    std::wstring CustomMusicDir() const { return m_modRoot + L"\\CustomMusic"; }

    int RescanCustomMusic() {
        SHCreateDirectoryExW(nullptr, CustomMusicDir().c_str(), nullptr);
        while (!m_tracks.empty() && m_tracks.back().stationId == "art_custom") {
            m_keyToIdx.erase(m_tracks.back().key);
            m_tracks.pop_back();
        }
        int added = ScanCustomMusicFolder();
        RebuildGroups();
        return added;
    }

    std::vector<int> CustomTrackIndices() const {
        std::vector<int> out;
        for (const auto& t : m_tracks) {
            if (t.stationId == "art_custom") out.push_back(t.index);
        }
        return out;
    }

    const std::vector<Track>& Tracks() const { return m_tracks; }
    const std::vector<StationGroup>& Stations() const { return m_stations; }
    const std::vector<ArtistGroup>& Artists() const { return m_artists; }
    const std::vector<std::string>& Favorites() const { return m_favorites; }
    const std::vector<Playlist>& Playlists() const { return m_playlists; }
    UserPrefs& Prefs() { return m_prefs; }
    const UserPrefs& Prefs() const { return m_prefs; }

    int FindTrackIndexByKey(const std::string& key) const {
        auto it = m_keyToIdx.find(key);
        return it == m_keyToIdx.end() ? -1 : it->second;
    }

    const Track* GetTrack(int idx) const {
        if (idx < 0 || idx >= int(m_tracks.size())) return nullptr;
        return &m_tracks[idx];
    }

    int FindStationIndex(const std::string& stationId) const {
        for (size_t i = 0; i < m_stations.size(); ++i) {
            if (m_stations[i].stationId == stationId) return int(i);
        }
        return -1;
    }

    bool IsFavorite(const std::string& key) const {
        return m_favSet.count(key) != 0;
    }

    void ToggleFavorite(const std::string& key) {
        if (key.empty()) return;
        if (m_favSet.count(key)) {
            m_favSet.erase(key);
            m_favorites.erase(std::remove(m_favorites.begin(), m_favorites.end(), key), m_favorites.end());
        } else {
            m_favSet.insert(key);
            m_favorites.insert(m_favorites.begin(), key);
        }
        SaveFavorites();
    }

    int CreatePlaylist(const std::string& name) {
        std::string clean = name;
        while (!clean.empty() && clean.front() == ' ') clean.erase(clean.begin());
        while (!clean.empty() && clean.back() == ' ') clean.pop_back();
        if (clean.empty()) return -1;
        Playlist pl;
        pl.id = "pl_" + std::to_string(GetTickCount64()) + "_" + std::to_string(m_playlists.size() + 1);
        pl.name = clean;
        m_playlists.push_back(std::move(pl));
        SavePlaylists();
        return int(m_playlists.size()) - 1;
    }

    void RenamePlaylist(int idx, const std::string& newName) {
        if (idx < 0 || idx >= int(m_playlists.size())) return;
        std::string clean = newName;
        while (!clean.empty() && clean.front() == ' ') clean.erase(clean.begin());
        while (!clean.empty() && clean.back() == ' ') clean.pop_back();
        if (clean.empty()) return;
        m_playlists[idx].name = clean;
        SavePlaylists();
    }

    void DeletePlaylist(int idx) {
        if (idx < 0 || idx >= int(m_playlists.size())) return;
        m_playlists.erase(m_playlists.begin() + idx);
        SavePlaylists();
    }

    bool PlaylistHasTrack(int plIdx, const std::string& key) const {
        if (plIdx < 0 || plIdx >= int(m_playlists.size())) return false;
        const auto& v = m_playlists[plIdx].trackKeys;
        return std::find(v.begin(), v.end(), key) != v.end();
    }

    void ToggleTrackInPlaylist(int plIdx, const std::string& key) {
        if (plIdx < 0 || plIdx >= int(m_playlists.size()) || key.empty()) return;
        auto& v = m_playlists[plIdx].trackKeys;
        auto it = std::find(v.begin(), v.end(), key);
        if (it != v.end()) v.erase(it);
        else v.push_back(key);
        SavePlaylists();
    }

    void RemoveTrackFromPlaylist(int plIdx, size_t posInPl) {
        if (plIdx < 0 || plIdx >= int(m_playlists.size())) return;
        auto& v = m_playlists[plIdx].trackKeys;
        if (posInPl < v.size()) {
            v.erase(v.begin() + posInPl);
            SavePlaylists();
        }
    }

    void AddRecent(const std::string& key) {
        if (key.empty()) return;
        m_prefs.lastTrackKey = key;
        auto& r = m_prefs.recentKeys;
        r.erase(std::remove(r.begin(), r.end(), key), r.end());
        r.insert(r.begin(), key);
        if (r.size() > 24) r.resize(24);
        SaveState();
    }

    void SaveState() {
        std::string j = "{\n";
        j += "  \"volume\": " + std::to_string(m_prefs.volume) + ",\n";
        j += "  \"muted\": " + std::string(m_prefs.muted ? "true" : "false") + ",\n";
        j += "  \"shuffle\": " + std::string(m_prefs.shuffle ? "true" : "false") + ",\n";
        j += "  \"repeat\": " + std::to_string(m_prefs.repeatMode) + ",\n";
        j += "  \"last\": \"" + EscapeJson(m_prefs.lastTrackKey) + "\",\n";
        j += "  \"recent\": [";
        for (size_t i = 0; i < m_prefs.recentKeys.size(); ++i) {
            if (i) j += ", ";
            j += "\"" + EscapeJson(m_prefs.recentKeys[i]) + "\"";
        }
        j += "]\n}\n";
        WriteAtomicUtf8(m_userDir + L"\\state.json", j);
    }

private:
    void LoadCatalog() {
        m_tracks.clear();
        m_stations.clear();
        m_artists.clear();
        m_keyToIdx.clear();

        std::string tsv;
        if (ReadWholeFileUtf8(m_modRoot + L"\\catalog.tsv", tsv)) {
            size_t pos = 0;
            bool first = true;
            while (pos < tsv.size()) {
                size_t nl = tsv.find('\n', pos);
                if (nl == std::string::npos) nl = tsv.size();
                std::string line = tsv.substr(pos, nl - pos);
                pos = nl + 1;
                if (!line.empty() && line.back() == '\r') line.pop_back();
                if (first) { first = false; continue; }
                if (line.empty()) continue;

                std::vector<std::string> cols;
                size_t a = 0;
                for (;;) {
                    size_t tb = line.find('\t', a);
                    if (tb == std::string::npos) { cols.push_back(line.substr(a)); break; }
                    cols.push_back(line.substr(a, tb - a));
                    a = tb + 1;
                }
                if (cols.size() < 9) continue;

                Track t;
                t.index = int(m_tracks.size());
                t.stationId = cols[1];
                t.stationName = cols[2];
                t.genre = cols[3];
                t.title = cols[4];
                t.artist = cols[5];
                t.durationMs = atoi(cols[6].c_str());
                t.awcRpf = cols[7];
                t.awcName = cols[8];
                t.key = t.stationId + "|" + t.awcName;
                m_keyToIdx[t.key] = t.index;
                m_tracks.push_back(std::move(t));
            }
        }

        ScanCustomMusicFolder();
        RebuildGroups();
    }

    int ScanCustomMusicFolder() {
        int added = 0;
        std::wstring customDir = CustomMusicDir();
        WIN32_FIND_DATAW fd{};
        HANDLE h = FindFirstFileW((customDir + L"\\*").c_str(), &fd);
        if (h != INVALID_HANDLE_VALUE) {
            do {
                if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue;
                const wchar_t* ext = PathFindExtensionW(fd.cFileName);
                if (!ext) continue;
                if (_wcsicmp(ext, L".mp3") != 0 && _wcsicmp(ext, L".wav") != 0 &&
                    _wcsicmp(ext, L".m4a") != 0 && _wcsicmp(ext, L".flac") != 0 &&
                    _wcsicmp(ext, L".aac") != 0) {
                    continue;
                }
                std::wstring stemW(fd.cFileName, ext - fd.cFileName);
                Track t;
                t.index = int(m_tracks.size());
                t.stationId = "art_custom";
                t.stationName = "Özel Müziklerim";
                t.genre = "Kişisel Arşiv";
                t.title = WideToUtf8(stemW);
                t.artist = "Yerel Dosya";
                t.durationMs = 0;
                t.customPath = customDir + L"\\" + fd.cFileName;
                t.key = "custom|" + WideToUtf8(fd.cFileName);
                m_keyToIdx[t.key] = t.index;
                m_tracks.push_back(std::move(t));
                ++added;
            } while (FindNextFileW(h, &fd));
            FindClose(h);
        }
        return added;
    }

    void RebuildGroups() {
        m_stations.clear();
        m_artists.clear();
        // Build StationGroups
        std::unordered_map<std::string, size_t> stMap;
        for (const auto& t : m_tracks) {
            auto it = stMap.find(t.stationId);
            if (it == stMap.end()) {
                stMap[t.stationId] = m_stations.size();
                StationGroup g;
                g.stationId = t.stationId;
                g.stationName = t.stationName;
                g.genre = t.genre;
                g.trackIndices.push_back(t.index);
                g.totalMs += t.durationMs;
                m_stations.push_back(std::move(g));
            } else {
                auto& g = m_stations[it->second];
                g.trackIndices.push_back(t.index);
                g.totalMs += t.durationMs;
            }
        }
        std::sort(m_stations.begin(), m_stations.end(), [](const StationGroup& a, const StationGroup& b) {
            if ((a.stationId == "art_custom") != (b.stationId == "art_custom")) return a.stationId == "art_custom";
            return a.trackIndices.size() > b.trackIndices.size();
        });

        // Build ArtistGroups
        std::map<std::string, std::vector<int>> artMap;
        for (const auto& t : m_tracks) {
            artMap[t.artist].push_back(t.index);
        }
        for (auto& kv : artMap) {
            m_artists.push_back({kv.first, std::move(kv.second)});
        }
        std::sort(m_artists.begin(), m_artists.end(), [](const ArtistGroup& a, const ArtistGroup& b) {
            return ToLowerAsciiTr(a.name) < ToLowerAsciiTr(b.name);
        });
    }

    void LoadFavorites() {
        m_favorites.clear();
        m_favSet.clear();
        std::string raw;
        if (!ReadWholeFileUtf8(m_userDir + L"\\favorites.json", raw)) return;
        size_t lb = raw.find('['), rb = raw.rfind(']');
        if (lb == std::string::npos || rb == std::string::npos || rb <= lb) return;
        for (const auto& k : ParseJsonStringArray(raw, lb + 1, rb)) {
            if (!k.empty() && m_favSet.insert(k).second) {
                m_favorites.push_back(k);
            }
        }
    }

    void SaveFavorites() {
        std::string j = "[\n";
        for (size_t i = 0; i < m_favorites.size(); ++i) {
            j += "  \"" + EscapeJson(m_favorites[i]) + "\"" + (i + 1 < m_favorites.size() ? "," : "") + "\n";
        }
        j += "]\n";
        WriteAtomicUtf8(m_userDir + L"\\favorites.json", j);
    }

    void LoadPlaylists() {
        m_playlists.clear();
        std::string raw;
        if (!ReadWholeFileUtf8(m_userDir + L"\\playlists.json", raw)) return;
        size_t pos = 0;
        while (pos < raw.size()) {
            size_t ob = raw.find('{', pos);
            if (ob == std::string::npos) break;
            size_t cb = raw.find('}', ob);
            if (cb == std::string::npos) break;
            std::string obj = raw.substr(ob, cb - ob + 1);
            Playlist pl;
            ExtractJsonStringField(obj, "id", pl.id);
            ExtractJsonStringField(obj, "name", pl.name);
            size_t tk = obj.find("\"tracks\"");
            if (tk != std::string::npos) {
                size_t lb = obj.find('[', tk);
                size_t rb = obj.find(']', tk);
                if (lb != std::string::npos && rb != std::string::npos && rb > lb) {
                    pl.trackKeys = ParseJsonStringArray(obj, lb + 1, rb);
                }
            }
            if (!pl.name.empty()) {
                if (pl.id.empty()) pl.id = "pl_" + std::to_string(m_playlists.size() + 1);
                m_playlists.push_back(std::move(pl));
            }
            pos = cb + 1;
        }
    }

    void SavePlaylists() {
        std::string j = "[\n";
        for (size_t i = 0; i < m_playlists.size(); ++i) {
            const auto& pl = m_playlists[i];
            j += "  {\n";
            j += "    \"id\": \"" + EscapeJson(pl.id) + "\",\n";
            j += "    \"name\": \"" + EscapeJson(pl.name) + "\",\n";
            j += "    \"tracks\": [";
            for (size_t k = 0; k < pl.trackKeys.size(); ++k) {
                if (k) j += ", ";
                j += "\"" + EscapeJson(pl.trackKeys[k]) + "\"";
            }
            j += "]\n  }" + std::string(i + 1 < m_playlists.size() ? "," : "") + "\n";
        }
        j += "]\n";
        WriteAtomicUtf8(m_userDir + L"\\playlists.json", j);
    }

    void LoadState() {
        std::string raw;
        if (!ReadWholeFileUtf8(m_userDir + L"\\state.json", raw)) return;
        auto numVal = [&](const char* key, float defVal) {
            std::string pat = std::string("\"") + key + "\"";
            size_t p = raw.find(pat);
            if (p == std::string::npos) return defVal;
            size_t c = raw.find(':', p + pat.size());
            if (c == std::string::npos) return defVal;
            return float(atof(raw.c_str() + c + 1));
        };
        auto boolVal = [&](const char* key, bool defVal) {
            std::string pat = std::string("\"") + key + "\"";
            size_t p = raw.find(pat);
            if (p == std::string::npos) return defVal;
            size_t c = raw.find(':', p + pat.size());
            if (c == std::string::npos) return defVal;
            size_t t = raw.find("true", c + 1), fl = raw.find("false", c + 1);
            if (t != std::string::npos && (fl == std::string::npos || t < fl) && t - c < 12) return true;
            if (fl != std::string::npos && fl - c < 12) return false;
            return defVal;
        };
        m_prefs.volume = std::clamp(numVal("volume", 0.75f), 0.0f, 1.0f);
        m_prefs.muted = boolVal("muted", false);
        m_prefs.shuffle = boolVal("shuffle", false);
        m_prefs.repeatMode = std::clamp(int(numVal("repeat", 0.0f)), 0, 2);
        ExtractJsonStringField(raw, "last", m_prefs.lastTrackKey);
        size_t rk = raw.find("\"recent\"");
        if (rk != std::string::npos) {
            size_t lb = raw.find('[', rk), rb = raw.find(']', rk);
            if (lb != std::string::npos && rb != std::string::npos && rb > lb) {
                m_prefs.recentKeys = ParseJsonStringArray(raw, lb + 1, rb);
            }
        }
    }

    std::wstring m_modRoot;
    std::wstring m_userDir;
    std::vector<Track> m_tracks;
    std::unordered_map<std::string, int> m_keyToIdx;
    std::vector<StationGroup> m_stations;
    std::vector<ArtistGroup> m_artists;
    std::vector<std::string> m_favorites;
    std::unordered_set<std::string> m_favSet;
    std::vector<Playlist> m_playlists;
    UserPrefs m_prefs;
};

}  // namespace kzmusic
