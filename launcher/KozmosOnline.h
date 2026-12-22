#pragma once
// KozmosOnline.h - Kozmos Online / TR RP (FasterMP / SixM p11) launcher integration
#include <windows.h>
#include <shellapi.h>
#include <tlhelp32.h>
#include <string>
#include <fstream>
#include <sstream>
#include <algorithm>
#include <cctype>

namespace kzon {

struct State {
    bool clientReady = false;
    bool serverReady = false;
    bool serverRunning = false;
    DWORD serverPid = 0;
    int whoMode = 0; // 0 = home, 1 = friends, 2 = everyone
    std::wstring serverName = L"Kozmos TR RP";
    std::wstring bindAddr = L"127.0.0.1:30120";
    ULONGLONG lastPollTick = 0;
    std::wstring statusMsg;
};

static State S;

inline std::wstring OnlineRoot(const std::wstring& baseDir) {
    return baseDir + L"\\kozmos\\online";
}
inline std::wstring ClientDir(const std::wstring& baseDir) {
    return OnlineRoot(baseDir) + L"\\client";
}
inline std::wstring ServerDir(const std::wstring& baseDir) {
    return OnlineRoot(baseDir) + L"\\server";
}
inline std::wstring ServerExe(const std::wstring& baseDir) {
    return ServerDir(baseDir) + L"\\sixm-server.exe";
}
inline std::wstring ServerToml(const std::wstring& baseDir) {
    return ServerDir(baseDir) + L"\\server.toml";
}

inline bool FileExists(const std::wstring& path) {
    DWORD a = GetFileAttributesW(path.c_str());
    return a != INVALID_FILE_ATTRIBUTES && !(a & FILE_ATTRIBUTE_DIRECTORY);
}

inline std::string TrimAscii(const std::string& s) {
    size_t a = 0, b = s.size();
    while (a < b && (s[a] == ' ' || s[a] == '\t' || s[a] == '\r' || s[a] == '\n')) ++a;
    while (b > a && (s[b - 1] == ' ' || s[b - 1] == '\t' || s[b - 1] == '\r' || s[b - 1] == '\n')) --b;
    return s.substr(a, b - a);
}

inline std::wstring Utf8ToWide(const std::string& u) {
    if (u.empty()) return {};
    int n = MultiByteToWideChar(CP_UTF8, 0, u.c_str(), static_cast<int>(u.size()), nullptr, 0);
    if (n <= 0) return {};
    std::wstring out(static_cast<size_t>(n), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, u.c_str(), static_cast<int>(u.size()), &out[0], n);
    return out;
}

inline std::string UnquoteToml(const std::string& raw) {
    std::string t = TrimAscii(raw);
    size_t h = t.find('#');
    if (h != std::string::npos) {
        // strip trailing comment only outside quotes
        bool inQ = false;
        for (size_t i = 0; i < t.size(); ++i) {
            if (t[i] == '"') inQ = !inQ;
            else if (t[i] == '#' && !inQ) { t = TrimAscii(t.substr(0, i)); break; }
        }
    }
    if (t.size() >= 2 && t.front() == '"' && t.back() == '"') {
        return t.substr(1, t.size() - 2);
    }
    return t;
}

inline DWORD FindServerPid() {
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap == INVALID_HANDLE_VALUE) return 0;
    PROCESSENTRY32W pe{};
    pe.dwSize = sizeof(pe);
    DWORD found = 0;
    if (Process32FirstW(snap, &pe)) {
        do {
            if (_wcsicmp(pe.szExeFile, L"sixm-server.exe") == 0) {
                found = pe.th32ProcessID;
                break;
            }
        } while (Process32NextW(snap, &pe));
    }
    CloseHandle(snap);
    return found;
}

inline void ParseServerToml(const std::wstring& path) {
    HANDLE h = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE,
                           nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return;
    DWORD sz = GetFileSize(h, nullptr);
    if (sz == INVALID_FILE_SIZE || sz == 0 || sz > 262144) { CloseHandle(h); return; }
    std::string content(sz, '\0');
    DWORD rd = 0;
    ReadFile(h, &content[0], sz, &rd, nullptr);
    CloseHandle(h);
    content.resize(rd);

    std::istringstream iss(content);
    std::string line, section;
    while (std::getline(iss, line)) {
        std::string t = TrimAscii(line);
        if (t.empty() || t[0] == '#') continue;
        if (t.front() == '[' && t.back() == ']') {
            section = TrimAscii(t.substr(1, t.size() - 2));
            continue;
        }
        size_t eq = t.find('=');
        if (eq == std::string::npos) continue;
        std::string k = TrimAscii(t.substr(0, eq));
        std::string v = UnquoteToml(t.substr(eq + 1));
        if (section.empty() && k == "who") {
            std::string low = v;
            std::transform(low.begin(), low.end(), low.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
            if (low == "friends" || low == "private") S.whoMode = 1;
            else if (low == "everyone") S.whoMode = 2;
            else S.whoMode = 0;
        } else if (section.empty() && k == "bind") {
            if (v.rfind("0.0.0.0:", 0) == 0) {
                S.bindAddr = L"127.0.0.1:" + Utf8ToWide(v.substr(8));
            } else if (!v.empty()) {
                S.bindAddr = Utf8ToWide(v);
            }
        } else if (section == "list" && k == "name" && !v.empty()) {
            S.serverName = Utf8ToWide(v);
        }
    }
}

inline void Refresh(const std::wstring& baseDir) {
    S.clientReady = FileExists(ClientDir(baseDir) + L"\\sixm.dll") &&
                    FileExists(ClientDir(baseDir) + L"\\sixm_host.dll");
    S.serverReady = FileExists(ServerExe(baseDir));
    S.serverPid = FindServerPid();
    S.serverRunning = (S.serverPid != 0);
    if (FileExists(ServerToml(baseDir))) {
        ParseServerToml(ServerToml(baseDir));
    }
    S.lastPollTick = GetTickCount64();
}

inline bool SetWhoMode(const std::wstring& baseDir, int mode) {
    mode = std::max(0, std::min(2, mode));
    const char* val = (mode == 1) ? "friends" : (mode == 2 ? "everyone" : "home");
    std::wstring path = ServerToml(baseDir);
    if (!FileExists(path)) {
        S.statusMsg = L"server.toml bulunamad\u0131.";
        return false;
    }
    HANDLE h = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE,
                           nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return false;
    DWORD sz = GetFileSize(h, nullptr);
    if (sz == INVALID_FILE_SIZE || sz > 262144) { CloseHandle(h); return false; }
    std::string content(sz, '\0');
    DWORD rd = 0;
    ReadFile(h, &content[0], sz, &rd, nullptr);
    CloseHandle(h);
    content.resize(rd);

    std::ostringstream oss;
    std::istringstream iss(content);
    std::string line;
    bool replaced = false;
    bool inSection = false;
    while (std::getline(iss, line)) {
        std::string raw = line;
        if (!raw.empty() && raw.back() == '\r') raw.pop_back();
        std::string t = TrimAscii(raw);
        if (!t.empty() && t.front() == '[' && t.back() == ']') inSection = true;
        if (!inSection && !replaced) {
            size_t eq = t.find('=');
            if (eq != std::string::npos && TrimAscii(t.substr(0, eq)) == "who" && (t.empty() || t[0] != '#')) {
                oss << "who = \"" << val << "\"\r\n";
                replaced = true;
                continue;
            }
        }
        oss << raw << "\r\n";
    }
    std::string out = replaced ? oss.str() : (std::string("who = \"") + val + "\"\r\n" + content);

    HANDLE hw = CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (hw == INVALID_HANDLE_VALUE) return false;
    DWORD wr = 0;
    WriteFile(hw, out.data(), static_cast<DWORD>(out.size()), &wr, nullptr);
    CloseHandle(hw);

    S.whoMode = mode;
    S.statusMsg = S.serverRunning
        ? L"Eri\u015Fim modu kaydedildi. De\u011Fi\u015Fiklik i\u00E7in sunucuyu yeniden ba\u015Flat."
        : L"Eri\u015Fim modu g\u00FCncellendi.";
    return true;
}

inline bool StartServer(const std::wstring& baseDir) {
    Refresh(baseDir);
    if (!S.serverReady) {
        S.statusMsg = L"sixm-server.exe bulunamad\u0131.";
        return false;
    }
    if (S.serverRunning) {
        S.statusMsg = L"Sunucu zaten \u00E7al\u0131\u015F\u0131yor.";
        return true;
    }
    std::wstring exe = ServerExe(baseDir);
    std::wstring dir = ServerDir(baseDir);
    STARTUPINFOW si{};
    si.cb = sizeof(si);
    si.dwFlags = STARTF_USESHOWWINDOW;
    si.wShowWindow = SW_SHOWMINNOACTIVE;
    PROCESS_INFORMATION pi{};
    std::wstring cmd = L"\"" + exe + L"\"";
    if (!CreateProcessW(nullptr, &cmd[0], nullptr, nullptr, FALSE, CREATE_NEW_CONSOLE,
                        nullptr, dir.c_str(), &si, &pi)) {
        S.statusMsg = L"Sunucu ba\u015Flat\u0131lamad\u0131.";
        return false;
    }
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    S.serverPid = pi.dwProcessId;
    S.serverRunning = true;
    S.lastPollTick = GetTickCount64();
    S.statusMsg = L"Kozmos TR RP sunucusu ba\u015Flat\u0131ld\u0131 (g\u00F6rev \u00E7ubu\u011Funda konsol a\u00E7\u0131k).";
    return true;
}

inline bool StopServer(const std::wstring& baseDir) {
    DWORD pid = FindServerPid();
    if (pid == 0) {
        S.serverRunning = false;
        S.serverPid = 0;
        S.statusMsg = L"Sunucu zaten kapal\u0131.";
        return true;
    }
    HANDLE h = OpenProcess(PROCESS_TERMINATE | SYNCHRONIZE, FALSE, pid);
    if (!h) {
        S.statusMsg = L"Sunucu kapat\u0131lamad\u0131 (yetki).";
        return false;
    }
    TerminateProcess(h, 0);
    WaitForSingleObject(h, 2500);
    CloseHandle(h);
    Refresh(baseDir);
    S.statusMsg = L"Sunucu durduruldu.";
    return true;
}

inline void OpenServerDir(HWND hwnd, const std::wstring& baseDir) {
    std::wstring dir = ServerDir(baseDir);
    ShellExecuteW(hwnd, L"open", dir.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
}

} // namespace kzon
