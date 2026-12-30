#pragma once
// KozmosOnline.h - Kozmos Online / TR RP (FasterMP / SixM p11) launcher integration
#include <windows.h>
#include <winhttp.h>
#include <bcrypt.h>
#include <shellapi.h>
#include <tlhelp32.h>
#include <cstdint>
#include <ctime>
#include <string>
#include <vector>
#include <fstream>
#include <sstream>
#include <algorithm>
#include <cctype>
#if defined(__has_include) && __has_include("KozmosKapiKey.inc")
#include "KozmosKapiKey.inc"
#else
#include "KozmosKapiKey.example.inc"
#endif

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
    mode = (std::max)(0, (std::min)(2, mode));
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

// ============================================================ Kozmos TR RP Gate & Auto-Join (v1.2.0)
static const char* kKozmosServerCertFp = "c11f56ac47a6b9a7fcfc720a1c54e33e8a098c8941aa63c6802243cfe547fca8";
static const char* kKozmosFallbackAddr = "";
static const wchar_t* kKozmosGateHost = L"";
static const INTERNET_PORT kKozmosGatePort = 30122;
static const wchar_t* kKozmosGatePath = L"/checkin";

inline std::string BytesToHexLower(const uint8_t* data, size_t n) {
    static const char* hx = "0123456789abcdef";
    std::string out;
    out.reserve(n * 2);
    for (size_t i = 0; i < n; ++i) {
        out.push_back(hx[data[i] >> 4]);
        out.push_back(hx[data[i] & 0x0F]);
    }
    return out;
}

inline void EnsureDirTreeSimple(const std::wstring& p) {
    for (size_t i = 3; i < p.size(); ++i) {
        if (p[i] == L'\\') CreateDirectoryW(p.substr(0, i).c_str(), nullptr);
    }
    CreateDirectoryW(p.c_str(), nullptr);
}

inline bool Sha512Bytes(const uint8_t* in, size_t len, uint8_t out[64]) {
    BCRYPT_ALG_HANDLE alg = nullptr;
    BCRYPT_HASH_HANDLE hh = nullptr;
    if (BCryptOpenAlgorithmProvider(&alg, BCRYPT_SHA512_ALGORITHM, nullptr, 0) != 0) return false;
    bool ok = false;
    if (BCryptCreateHash(alg, &hh, nullptr, 0, nullptr, 0, 0) == 0) {
        if (BCryptHashData(hh, const_cast<PUCHAR>(in), static_cast<ULONG>(len), 0) == 0 &&
            BCryptFinishHash(hh, out, 64, 0) == 0) {
            ok = true;
        }
        BCryptDestroyHash(hh);
    }
    BCryptCloseAlgorithmProvider(alg, 0);
    return ok;
}

inline std::string HmacSha256Hex(const uint8_t* secret, size_t secretLen, const std::string& msg) {
    BCRYPT_ALG_HANDLE alg = nullptr;
    BCRYPT_HASH_HANDLE hh = nullptr;
    std::string hex;
    if (BCryptOpenAlgorithmProvider(&alg, BCRYPT_SHA256_ALGORITHM, nullptr, BCRYPT_ALG_HANDLE_HMAC_FLAG) != 0) return hex;
    if (BCryptCreateHash(alg, &hh, nullptr, 0, const_cast<PUCHAR>(secret), static_cast<ULONG>(secretLen), 0) == 0) {
        uint8_t digest[32]{};
        if (BCryptHashData(hh, reinterpret_cast<PUCHAR>(const_cast<char*>(msg.data())), static_cast<ULONG>(msg.size()), 0) == 0 &&
            BCryptFinishHash(hh, digest, 32, 0) == 0) {
            hex = BytesToHexLower(digest, 32);
        }
        BCryptDestroyHash(hh);
    }
    BCryptCloseAlgorithmProvider(alg, 0);
    return hex;
}

// TweetNaCl-style GF(2^255-19) Ed25519 public key derivation (RFC 8032 exact)
namespace ed {
    using gf = int64_t[16];
    inline void setgf(gf o, const int64_t v[16]) { for (int i = 0; i < 16; ++i) o[i] = v[i]; }
    inline void car25519(gf o) {
        for (int i = 0; i < 16; ++i) {
            o[i] += (1LL << 16);
            int64_t c = o[i] >> 16;
            o[(i + 1) * (i < 15)] += c - 1 + 37 * (c - 1) * (i == 15);
            o[i] -= c * (1LL << 16);
        }
    }
    inline void sel25519(gf p, gf q, int b) {
        int64_t c = ~static_cast<int64_t>(b - 1);
        for (int i = 0; i < 16; ++i) {
            int64_t t = c & (p[i] ^ q[i]);
            p[i] ^= t;
            q[i] ^= t;
        }
    }
    inline void pack25519(uint8_t o[32], const gf n) {
        gf m, t;
        for (int i = 0; i < 16; ++i) t[i] = n[i];
        car25519(t); car25519(t); car25519(t);
        for (int j = 0; j < 2; ++j) {
            m[0] = t[0] - 0xffed;
            for (int i = 1; i < 15; ++i) {
                m[i] = t[i] - 0xffff - ((m[i - 1] >> 16) & 1);
                m[i - 1] &= 0xffff;
            }
            m[15] = t[15] - 0x7fff - ((m[14] >> 16) & 1);
            int b = static_cast<int>((m[15] >> 16) & 1);
            m[14] &= 0xffff;
            sel25519(t, m, 1 - b);
        }
        for (int i = 0; i < 16; ++i) {
            o[2 * i] = static_cast<uint8_t>(t[i] & 0xff);
            o[2 * i + 1] = static_cast<uint8_t>(t[i] >> 8);
        }
    }
    inline uint8_t par25519(const gf a) {
        uint8_t d[32];
        pack25519(d, a);
        return d[0] & 1;
    }
    inline void A(gf o, const gf a, const gf b) { for (int i = 0; i < 16; ++i) o[i] = a[i] + b[i]; }
    inline void Z(gf o, const gf a, const gf b) { for (int i = 0; i < 16; ++i) o[i] = a[i] - b[i]; }
    inline void M(gf o, const gf a, const gf b) {
        int64_t t[31]{};
        for (int i = 0; i < 16; ++i)
            for (int j = 0; j < 16; ++j)
                t[i + j] += a[i] * b[j];
        for (int i = 0; i < 15; ++i) t[i] += 38 * t[i + 16];
        for (int i = 0; i < 16; ++i) o[i] = t[i];
        car25519(o); car25519(o);
    }
    inline void S(gf o, const gf a) { M(o, a, a); }
    inline void inv25519(gf o, const gf i) {
        gf c;
        for (int a = 0; a < 16; ++a) c[a] = i[a];
        for (int a = 253; a >= 0; --a) {
            S(c, c);
            if (a != 2 && a != 4) M(c, c, i);
        }
        for (int a = 0; a < 16; ++a) o[a] = c[a];
    }
    inline void add(gf p[4], gf q[4]) {
        static const int64_t kD2[16] = {0xf159, 0x26b2, 0x9b94, 0xebd6, 0xb156, 0x8283, 0x149a, 0x00e0,
                                        0xd130, 0xeef3, 0x80f2, 0x198e, 0xfce7, 0x56df, 0xd9dc, 0x2406};
        gf a, b, c, d, t, e, f, g, h;
        Z(a, p[1], p[0]); Z(t, q[1], q[0]); M(a, a, t);
        A(b, p[0], p[1]); A(t, q[0], q[1]); M(b, b, t);
        M(c, p[3], q[3]); M(c, c, kD2);
        M(d, p[2], q[2]); A(d, d, d);
        Z(e, b, a); Z(f, d, c); A(g, d, c); A(h, b, a);
        M(p[0], e, f); M(p[1], h, g); M(p[2], g, f); M(p[3], e, h);
    }
    inline void cswap(gf p[4], gf q[4], uint8_t b) {
        for (int i = 0; i < 4; ++i) sel25519(p[i], q[i], b);
    }
    inline void pack(uint8_t r[32], gf p[4]) {
        gf tx, ty, zi;
        inv25519(zi, p[2]);
        M(tx, p[0], zi);
        M(ty, p[1], zi);
        pack25519(r, ty);
        r[31] ^= par25519(tx) << 7;
    }
    inline void scalarmult(gf p[4], gf q[4], const uint8_t s[32]) {
        static const int64_t gf0[16]{};
        static const int64_t gf1[16]{1};
        setgf(p[0], gf0); setgf(p[1], gf1); setgf(p[2], gf1); setgf(p[3], gf0);
        for (int i = 255; i >= 0; --i) {
            uint8_t b = (s[i / 8] >> (i & 7)) & 1;
            cswap(p, q, b);
            add(q, p);
            add(p, p);
            cswap(p, q, b);
        }
    }
    inline void scalarbase(gf p[4], const uint8_t s[32]) {
        static const int64_t kX[16] = {0xd51a, 0x8f25, 0x2d60, 0xc956, 0xa7b2, 0x9525, 0xc760, 0x692c,
                                       0xdc5c, 0xfdd6, 0xe231, 0xc0a4, 0x53fe, 0xcd6e, 0x36d3, 0x2169};
        static const int64_t kY[16] = {0x6658, 0x6666, 0x6666, 0x6666, 0x6666, 0x6666, 0x6666, 0x6666,
                                       0x6666, 0x6666, 0x6666, 0x6666, 0x6666, 0x6666, 0x6666, 0x6666};
        static const int64_t gf1[16]{1};
        gf q[4];
        setgf(q[0], kX); setgf(q[1], kY); setgf(q[2], gf1); M(q[3], kX, kY);
        scalarmult(p, q, s);
    }
} // namespace ed

inline bool Ed25519PubFromSeed(const uint8_t seed[32], uint8_t pk[32]) {
    uint8_t d[64]{};
    if (!Sha512Bytes(seed, 32, d)) return false;
    d[0] &= 248;
    d[31] &= 127;
    d[31] |= 64;
    ed::gf p[4];
    ed::scalarbase(p, d);
    ed::pack(pk, p);
    SecureZeroMemory(d, sizeof(d));
    return true;
}

inline std::wstring SixmDataDir() {
    wchar_t lad[MAX_PATH]{};
    DWORD n = GetEnvironmentVariableW(L"LOCALAPPDATA", lad, MAX_PATH);
    if (n == 0 || n >= MAX_PATH) return {};
    return std::wstring(lad) + L"\\larp\\mods-data\\sixm";
}

inline bool EnsureIdentityPublicKeyHex(std::string& outHex64) {
    static const uint8_t kPrefix[16] = {
        0x30, 0x51, 0x02, 0x01, 0x01, 0x30, 0x05, 0x06,
        0x03, 0x2b, 0x65, 0x70, 0x04, 0x22, 0x04, 0x20
    };
    static const uint8_t kMid[3] = {0x81, 0x21, 0x00};

    std::wstring dir = SixmDataDir();
    if (dir.empty()) return false;
    EnsureDirTreeSimple(dir);
    std::wstring keyPath = dir + L"\\identity.key";

    // Read existing PKCS#8 v2 key if valid
    HANDLE h = CreateFileW(keyPath.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE,
                           nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h != INVALID_HANDLE_VALUE) {
        uint8_t buf[128]{};
        DWORD rd = 0;
        BOOL ok = ReadFile(h, buf, sizeof(buf), &rd, nullptr);
        CloseHandle(h);
        if (ok && rd == 83 && memcmp(buf, kPrefix, 16) == 0 && memcmp(buf + 48, kMid, 3) == 0) {
            outHex64 = BytesToHexLower(buf + 51, 32);
            SecureZeroMemory(buf, sizeof(buf));
            return true;
        }
        SecureZeroMemory(buf, sizeof(buf));
    }

    // Generate fresh RFC 8032 Ed25519 identity key in exact PKCS#8 v2 format
    uint8_t seed[32]{};
    uint8_t pk[32]{};
    if (BCryptGenRandom(nullptr, seed, 32, BCRYPT_USE_SYSTEM_PREFERRED_RNG) != 0) return false;
    if (!Ed25519PubFromSeed(seed, pk)) {
        SecureZeroMemory(seed, sizeof(seed));
        return false;
    }
    uint8_t doc[83]{};
    memcpy(doc, kPrefix, 16);
    memcpy(doc + 16, seed, 32);
    memcpy(doc + 48, kMid, 3);
    memcpy(doc + 51, pk, 32);
    SecureZeroMemory(seed, sizeof(seed));

    std::wstring tmp = keyPath + L".tmp";
    HANDLE hw = CreateFileW(tmp.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (hw == INVALID_HANDLE_VALUE) {
        SecureZeroMemory(doc, sizeof(doc));
        return false;
    }
    DWORD wr = 0;
    BOOL wok = WriteFile(hw, doc, 83, &wr, nullptr);
    CloseHandle(hw);
    SecureZeroMemory(doc, sizeof(doc));
    if (!wok || wr != 83) {
        DeleteFileW(tmp.c_str());
        return false;
    }
    if (!MoveFileExW(tmp.c_str(), keyPath.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
        DeleteFileW(tmp.c_str());
        return false;
    }
    outHex64 = BytesToHexLower(pk, 32);
    return true;
}

inline bool CheckInGate(const std::string& pubHex64) {
    if (pubHex64.size() != 64) return false;
    uint8_t secret[64]{};
    for (int i = 0; i < 64; ++i) secret[i] = static_cast<uint8_t>(kKapiMask[i] ^ kKapiXor[i]);
    int64_t ts = static_cast<int64_t>(std::time(nullptr));
    std::string msg = "kozmos-kapi-v1:" + pubHex64 + ":" + std::to_string(ts);
    std::string sig = HmacSha256Hex(secret, 64, msg);
    SecureZeroMemory(secret, sizeof(secret));
    if (sig.size() != 64) return false;

    std::string body = "{\"key\":\"" + pubHex64 + "\",\"ts\":" + std::to_string(ts) + ",\"sig\":\"" + sig + "\"}";
    bool ok = false;
    HINTERNET hSes = WinHttpOpen(L"KozmosLauncher/1.2", WINHTTP_ACCESS_TYPE_DEFAULT_PROXY, nullptr, nullptr, 0);
    if (hSes) {
        WinHttpSetTimeouts(hSes, 3500, 3500, 3500, 3500);
        HINTERNET hCon = WinHttpConnect(hSes, kKozmosGateHost, kKozmosGatePort, 0);
        if (hCon) {
            HINTERNET hReq = WinHttpOpenRequest(hCon, L"POST", kKozmosGatePath, nullptr,
                                                WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, 0);
            if (hReq) {
                const wchar_t* hdr = L"Content-Type: application/json\r\n";
                if (WinHttpSendRequest(hReq, hdr, static_cast<DWORD>(wcslen(hdr)),
                                       const_cast<char*>(body.data()), static_cast<DWORD>(body.size()),
                                       static_cast<DWORD>(body.size()), 0) &&
                    WinHttpReceiveResponse(hReq, nullptr)) {
                    DWORD code = 0, csz = sizeof(code);
                    if (WinHttpQueryHeaders(hReq, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                                            WINHTTP_HEADER_NAME_BY_INDEX, &code, &csz, WINHTTP_NO_HEADER_INDEX)) {
                        ok = (code == 200);
                    }
                }
                WinHttpCloseHandle(hReq);
            }
            WinHttpCloseHandle(hCon);
        }
        WinHttpCloseHandle(hSes);
    }
    return ok;
}

inline std::string ExtractJsonStringField(const std::string& obj, const char* fieldName) {
    std::string pat = std::string("\"") + fieldName + "\"";
    size_t p = obj.find(pat);
    if (p == std::string::npos) return {};
    p = obj.find(':', p + pat.size());
    if (p == std::string::npos) return {};
    ++p;
    while (p < obj.size() && (obj[p] == ' ' || obj[p] == '\t' || obj[p] == '\r' || obj[p] == '\n')) ++p;
    if (p >= obj.size() || obj[p] != '"') return {};
    ++p;
    size_t e = obj.find('"', p);
    if (e == std::string::npos) return {};
    return obj.substr(p, e - p);
}

inline bool ResolveLiveAddressAndWriteLaunchJoin() {
    std::string addr = kKozmosFallbackAddr;
    HINTERNET hSes = WinHttpOpen(L"KozmosLauncher/1.2", WINHTTP_ACCESS_TYPE_DEFAULT_PROXY, nullptr, nullptr, 0);
    if (hSes) {
        WinHttpSetTimeouts(hSes, 3000, 3000, 3000, 3000);
        HINTERNET hCon = WinHttpConnect(hSes, L"sixm-servers.vercel.app", INTERNET_DEFAULT_HTTPS_PORT, 0);
        if (hCon) {
            HINTERNET hReq = WinHttpOpenRequest(hCon, L"GET", L"/api/servers", nullptr,
                                                WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE);
            if (hReq) {
                if (WinHttpSendRequest(hReq, WINHTTP_NO_ADDITIONAL_HEADERS, 0, nullptr, 0, 0, 0) &&
                    WinHttpReceiveResponse(hReq, nullptr)) {
                    std::string resp;
                    DWORD avail = 0;
                    while (WinHttpQueryDataAvailable(hReq, &avail) && avail > 0 && resp.size() < (1u << 20)) {
                        std::string chunk(avail, '\0');
                        DWORD rd = 0;
                        if (!WinHttpReadData(hReq, &chunk[0], avail, &rd) || rd == 0) break;
                        resp.append(chunk.data(), rd);
                    }
                    std::string low = resp;
                    std::transform(low.begin(), low.end(), low.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
                    size_t hit = low.find(kKozmosServerCertFp);
                    if (hit != std::string::npos) {
                        size_t ob = resp.rfind('{', hit);
                        size_t oe = resp.find('}', hit);
                        if (ob != std::string::npos && oe != std::string::npos && oe > ob) {
                            std::string entry = resp.substr(ob, oe - ob + 1);
                            std::string cand = ExtractJsonStringField(entry, "join");
                            if (cand.empty()) cand = ExtractJsonStringField(entry, "address");
                            if (cand.empty()) cand = ExtractJsonStringField(entry, "addr");
                            if (cand.empty()) cand = ExtractJsonStringField(entry, "endpoint");
                            if (!cand.empty() && cand.find(':') != std::string::npos && cand.size() <= 64) {
                                addr = cand;
                            }
                        }
                    }
                }
                WinHttpCloseHandle(hReq);
            }
            WinHttpCloseHandle(hCon);
        }
        WinHttpCloseHandle(hSes);
    }

    std::wstring dir = SixmDataDir();
    if (dir.empty()) return false;
    EnsureDirTreeSimple(dir);
    std::wstring joinPath = dir + L"\\launch-join.txt";
    std::string line = addr + " " + kKozmosServerCertFp + " any\n";
    HANDLE hw = CreateFileW(joinPath.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (hw == INVALID_HANDLE_VALUE) return false;
    DWORD wr = 0;
    BOOL ok = WriteFile(hw, line.data(), static_cast<DWORD>(line.size()), &wr, nullptr);
    CloseHandle(hw);
    // Ensure FasterMP boots directly into Online Free Roam (never Story Mode) on Launcher Online launches
    std::wstring modePath = dir + L"\\start-mode.txt";
    HANDLE hm = CreateFileW(modePath.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (hm != INVALID_HANDLE_VALUE) {
        const char modeStr[] = "free";
        DWORD mwr = 0;
        WriteFile(hm, modeStr, 4, &mwr, nullptr);
        CloseHandle(hm);
    }
    return ok && wr == line.size();
}

inline bool PrepareKozmosOnlineJoin() {
    std::string pubHex;
    bool gateOk = false;
    if (EnsureIdentityPublicKeyHex(pubHex)) {
        gateOk = CheckInGate(pubHex);
    }
    bool joinOk = ResolveLiveAddressAndWriteLaunchJoin();
    S.statusMsg = gateOk ? L"Kozmos TR RP giri\u015F onay\u0131 al\u0131nd\u0131."
                         : L"Kozmos TR RP ba\u011Flant\u0131s\u0131 haz\u0131rlan\u0131yor...";
    return joinOk;
}

} // namespace kzon
