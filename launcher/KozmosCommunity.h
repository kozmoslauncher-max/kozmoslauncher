#pragma once
#include <windows.h>
#include <dpapi.h>
#include <winhttp.h>
#include <gdiplus.h>
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#ifndef WM_KZ_COM_DONE
#define WM_KZ_COM_DONE (WM_APP + 25)
#endif

namespace kzcom {

static constexpr const wchar_t* kApiHost = L"kozmos-topluluk.kozmoslauncher.workers.dev";

enum OpKind {
    OP_FEED = 1,
    OP_AUTH = 2,
    OP_POST = 3,
    OP_LIKE = 4,
    OP_DELETE = 5,
    OP_LOGOUT = 6,
    OP_TRANSLATE = 7,
    OP_REPLY = 8,
    OP_DELETE_REPLY = 9,
};

struct Reply {
    long long id = 0;
    long long postId = 0;
    std::wstring username;
    std::wstring role;
    std::wstring body;
    int avatarColor = 0;
    bool mine = false;
    long long createdAt = 0;
};

struct Post {
    long long id = 0;
    std::wstring username;
    std::wstring role;
    std::wstring body;
    int avatarColor = 0;
    int likes = 0;
    bool likedByMe = false;
    bool mine = false;
    long long createdAt = 0;
    std::wstring translatedBody;
    std::wstring translatedFrom;
    std::wstring translatedTo;
    bool showTranslated = false;
    bool translating = false;
    bool sameLang = false;
    std::vector<Reply> replies;
};

struct Result {
    int op = 0;
    bool ok = false;
    int httpStatus = 0;
    bool isRegister = false;
    std::wstring errorMsg;
    std::wstring token;
    std::wstring username;
    std::wstring role;
    int avatarColor = 0;
    int totalUsers = 0;
    int totalPosts = 0;
    std::vector<Post> posts;
    Post createdPost;
    Reply createdReply;
    long long targetPostId = 0;
    long long targetReplyId = 0;
    int likes = 0;
    bool likedByMe = false;
    bool sessionExpired = false;
    std::wstring translatedBody;
    std::wstring srcLang;
    std::wstring dstLang;
    bool sameLang = false;
};

struct State {
    std::wstring baseDir;
    bool loggedIn = false;
    std::wstring token;
    std::wstring username;
    std::wstring role;
    int avatarColor = 0;

    bool regMode = false;
    int focusField = 0;  // 0=none, 1=user, 2=pass, 3=post, 4=reply
    std::wstring inUser;
    std::wstring inPass;
    std::wstring inPost;
    long long replyTargetPostId = 0;
    std::wstring inReply;

    bool loading = false;
    bool busy = false;
    bool fetchedOnce = false;
    ULONGLONG lastFetchTick = 0;

    int totalUsers = 0;
    int totalPosts = 0;
    std::vector<Post> posts;

    int scrollY = 0;
    int scrollMax = 0;

    std::wstring statusMsg;
    bool statusIsErr = false;
};

static State S;

inline Gdiplus::Color AvatarColor(int idx) {
    static const Gdiplus::Color kPal[8] = {
        Gdiplus::Color(255, 232, 118, 34),  // Kozmos Turuncu
        Gdiplus::Color(255, 52, 132, 240),  // Vice Mavi
        Gdiplus::Color(255, 42, 184, 122),  // Zumrut
        Gdiplus::Color(255, 224, 168, 52),  // Altin
        Gdiplus::Color(255, 168, 92, 236),  // Mor
        Gdiplus::Color(255, 224, 86, 118),  // Mercan
        Gdiplus::Color(255, 38, 178, 198),  // Turkuaz
        Gdiplus::Color(255, 132, 146, 228), // Indigo
    };
    int k = idx % 8;
    if (k < 0) k += 8;
    return kPal[k];
}

inline std::string WideToUtf8(const std::wstring& w) {
    if (w.empty()) return "";
    int n = WideCharToMultiByte(CP_UTF8, 0, w.data(), static_cast<int>(w.size()), nullptr, 0, nullptr, nullptr);
    if (n <= 0) return "";
    std::string out(static_cast<size_t>(n), '\0');
    WideCharToMultiByte(CP_UTF8, 0, w.data(), static_cast<int>(w.size()), &out[0], n, nullptr, nullptr);
    return out;
}

inline std::wstring Utf8ToWide(const std::string& s) {
    if (s.empty()) return L"";
    int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), nullptr, 0);
    if (n <= 0) return L"";
    std::wstring out(static_cast<size_t>(n), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), &out[0], n);
    return out;
}

inline std::string JsonEscape(const std::string& s) {
    std::string out;
    out.reserve(s.size() + 8);
    for (unsigned char c : s) {
        if (c == '"') out += "\\\"";
        else if (c == '\\') out += "\\\\";
        else if (c == '\b') out += "\\b";
        else if (c == '\f') out += "\\f";
        else if (c == '\n') out += "\\n";
        else if (c == '\r') out += "\\r";
        else if (c == '\t') out += "\\t";
        else if (c < 0x20) {
            char b[8];
            snprintf(b, sizeof(b), "\\u%04x", c);
            out += b;
        } else {
            out.push_back(static_cast<char>(c));
        }
    }
    return out;
}

// ------------------------------------------------------------------ minimal JSON helpers
inline void SkipWs(const std::string& s, size_t& i) {
    while (i < s.size() && (s[i] == ' ' || s[i] == '\t' || s[i] == '\r' || s[i] == '\n')) ++i;
}

inline void AppendCodePointUtf8(std::string& out, unsigned int cp) {
    if (cp <= 0x7Fu) {
        out.push_back(static_cast<char>(cp));
    } else if (cp <= 0x7FFu) {
        out.push_back(static_cast<char>(0xC0u | (cp >> 6)));
        out.push_back(static_cast<char>(0x80u | (cp & 0x3Fu)));
    } else if (cp <= 0xFFFFu) {
        out.push_back(static_cast<char>(0xE0u | (cp >> 12)));
        out.push_back(static_cast<char>(0x80u | ((cp >> 6) & 0x3Fu)));
        out.push_back(static_cast<char>(0x80u | (cp & 0x3Fu)));
    } else if (cp <= 0x10FFFFu) {
        out.push_back(static_cast<char>(0xF0u | (cp >> 18)));
        out.push_back(static_cast<char>(0x80u | ((cp >> 12) & 0x3Fu)));
        out.push_back(static_cast<char>(0x80u | ((cp >> 6) & 0x3Fu)));
        out.push_back(static_cast<char>(0x80u | (cp & 0x3Fu)));
    }
}

inline bool ParseHex4(const std::string& s, size_t pos, unsigned int& val) {
    if (pos + 4 > s.size()) return false;
    unsigned int r = 0;
    for (int k = 0; k < 4; ++k) {
        char c = s[pos + k];
        r <<= 4;
        if (c >= '0' && c <= '9') r |= static_cast<unsigned int>(c - '0');
        else if (c >= 'a' && c <= 'f') r |= static_cast<unsigned int>(10 + c - 'a');
        else if (c >= 'A' && c <= 'F') r |= static_cast<unsigned int>(10 + c - 'A');
        else return false;
    }
    val = r;
    return true;
}

inline bool ParseJsonStringAt(const std::string& s, size_t& i, std::string& out) {
    SkipWs(s, i);
    if (i >= s.size() || s[i] != '"') return false;
    ++i;
    out.clear();
    while (i < s.size()) {
        char c = s[i++];
        if (c == '"') return true;
        if (c == '\\' && i < s.size()) {
            char e = s[i++];
            if (e == '"') out.push_back('"');
            else if (e == '\\') out.push_back('\\');
            else if (e == '/') out.push_back('/');
            else if (e == 'b') out.push_back('\b');
            else if (e == 'f') out.push_back('\f');
            else if (e == 'n') out.push_back('\n');
            else if (e == 'r') out.push_back('\r');
            else if (e == 't') out.push_back('\t');
            else if (e == 'u') {
                unsigned int cp = 0;
                if (ParseHex4(s, i, cp)) {
                    i += 4;
                    if (cp >= 0xD800u && cp <= 0xDBFFu && i + 6 <= s.size() && s[i] == '\\' && s[i + 1] == 'u') {
                        unsigned int lo = 0;
                        if (ParseHex4(s, i + 2, lo) && lo >= 0xDC00u && lo <= 0xDFFFu) {
                            i += 6;
                            cp = 0x10000u + (((cp - 0xD800u) << 10) | (lo - 0xDC00u));
                        }
                    }
                    AppendCodePointUtf8(out, cp);
                }
            }
        } else {
            out.push_back(c);
        }
    }
    return false;
}

inline bool FindTopKeyValuePos(const std::string& obj, const char* key, size_t& valPos) {
    size_t i = 0;
    SkipWs(obj, i);
    if (i >= obj.size() || obj[i] != '{') return false;
    ++i;
    while (i < obj.size()) {
        SkipWs(obj, i);
        if (i >= obj.size() || obj[i] == '}') return false;
        std::string k;
        if (!ParseJsonStringAt(obj, i, k)) return false;
        SkipWs(obj, i);
        if (i >= obj.size() || obj[i] != ':') return false;
        ++i;
        SkipWs(obj, i);
        if (k == key) {
            valPos = i;
            return true;
        }
        // skip value
        if (i >= obj.size()) return false;
        if (obj[i] == '"') {
            std::string dummy;
            if (!ParseJsonStringAt(obj, i, dummy)) return false;
        } else if (obj[i] == '{' || obj[i] == '[') {
            int depth = 0;
            bool inStr = false;
            while (i < obj.size()) {
                char c = obj[i++];
                if (inStr) {
                    if (c == '\\' && i < obj.size()) ++i;
                    else if (c == '"') inStr = false;
                } else {
                    if (c == '"') inStr = true;
                    else if (c == '{' || c == '[') ++depth;
                    else if (c == '}' || c == ']') {
                        --depth;
                        if (depth == 0) break;
                    }
                }
            }
        } else {
            while (i < obj.size() && obj[i] != ',' && obj[i] != '}') ++i;
        }
        SkipWs(obj, i);
        if (i < obj.size() && obj[i] == ',') ++i;
    }
    return false;
}

inline std::string ExtractJsonObject(const std::string& obj, const char* key) {
    size_t pos = 0;
    if (!FindTopKeyValuePos(obj, key, pos) || pos >= obj.size() || obj[pos] != '{') return "";
    size_t start = pos;
    int depth = 0;
    bool inStr = false;
    while (pos < obj.size()) {
        char c = obj[pos++];
        if (inStr) {
            if (c == '\\' && pos < obj.size()) ++pos;
            else if (c == '"') inStr = false;
        } else {
            if (c == '"') inStr = true;
            else if (c == '{') ++depth;
            else if (c == '}') {
                --depth;
                if (depth == 0) return obj.substr(start, pos - start);
            }
        }
    }
    return "";
}

inline std::string ExtractJsonString(const std::string& obj, const char* key) {
    size_t pos = 0;
    if (!FindTopKeyValuePos(obj, key, pos)) return "";
    std::string out;
    if (ParseJsonStringAt(obj, pos, out)) return out;
    return "";
}

inline long long ExtractJsonInt(const std::string& obj, const char* key, long long defVal = 0) {
    size_t pos = 0;
    if (!FindTopKeyValuePos(obj, key, pos) || pos >= obj.size()) return defVal;
    char* endp = nullptr;
    long long v = _strtoi64(obj.c_str() + pos, &endp, 10);
    return (endp != obj.c_str() + pos) ? v : defVal;
}

inline bool ExtractJsonBool(const std::string& obj, const char* key, bool defVal = false) {
    size_t pos = 0;
    if (!FindTopKeyValuePos(obj, key, pos)) return defVal;
    if (obj.compare(pos, 4, "true") == 0) return true;
    if (obj.compare(pos, 5, "false") == 0) return false;
    return defVal;
}

inline Reply ParseReplyObj(const std::string& obj) {
    Reply r;
    r.id = ExtractJsonInt(obj, "id", 0);
    r.postId = ExtractJsonInt(obj, "postId", 0);
    r.username = Utf8ToWide(ExtractJsonString(obj, "username"));
    r.role = Utf8ToWide(ExtractJsonString(obj, "role"));
    r.body = Utf8ToWide(ExtractJsonString(obj, "body"));
    r.avatarColor = static_cast<int>(ExtractJsonInt(obj, "avatarColor", 0));
    r.mine = ExtractJsonBool(obj, "mine", false);
    r.createdAt = ExtractJsonInt(obj, "createdAt", 0);
    return r;
}

inline std::vector<Reply> ParseRepliesArray(const std::string& obj) {
    std::vector<Reply> list;
    size_t pos = 0;
    if (!FindTopKeyValuePos(obj, "replies", pos) || pos >= obj.size() || obj[pos] != '[') return list;
    ++pos;
    while (pos < obj.size()) {
        SkipWs(obj, pos);
        if (pos >= obj.size() || obj[pos] == ']') break;
        if (obj[pos] == '{') {
            size_t start = pos;
            int depth = 0;
            bool inStr = false;
            while (pos < obj.size()) {
                char c = obj[pos++];
                if (inStr) {
                    if (c == '\\' && pos < obj.size()) ++pos;
                    else if (c == '"') inStr = false;
                } else {
                    if (c == '"') inStr = true;
                    else if (c == '{') ++depth;
                    else if (c == '}') {
                        --depth;
                        if (depth == 0) break;
                    }
                }
            }
            Reply r = ParseReplyObj(obj.substr(start, pos - start));
            if (r.id > 0) list.push_back(std::move(r));
        } else {
            ++pos;
        }
        SkipWs(obj, pos);
        if (pos < obj.size() && obj[pos] == ',') ++pos;
    }
    return list;
}

inline Post ParsePostObj(const std::string& obj) {
    Post p;
    p.id = ExtractJsonInt(obj, "id", 0);
    p.username = Utf8ToWide(ExtractJsonString(obj, "username"));
    p.role = Utf8ToWide(ExtractJsonString(obj, "role"));
    p.body = Utf8ToWide(ExtractJsonString(obj, "body"));
    p.avatarColor = static_cast<int>(ExtractJsonInt(obj, "avatarColor", 0));
    p.likes = static_cast<int>(ExtractJsonInt(obj, "likes", 0));
    p.likedByMe = ExtractJsonBool(obj, "likedByMe", false);
    p.mine = ExtractJsonBool(obj, "mine", false);
    p.createdAt = ExtractJsonInt(obj, "createdAt", 0);
    p.replies = ParseRepliesArray(obj);
    return p;
}

inline std::vector<Post> ParsePostsArray(const std::string& resp) {
    std::vector<Post> list;
    size_t pos = 0;
    if (!FindTopKeyValuePos(resp, "posts", pos) || pos >= resp.size() || resp[pos] != '[') return list;
    ++pos;
    while (pos < resp.size()) {
        SkipWs(resp, pos);
        if (pos >= resp.size() || resp[pos] == ']') break;
        if (resp[pos] == '{') {
            size_t start = pos;
            int depth = 0;
            bool inStr = false;
            while (pos < resp.size()) {
                char c = resp[pos++];
                if (inStr) {
                    if (c == '\\' && pos < resp.size()) ++pos;
                    else if (c == '"') inStr = false;
                } else {
                    if (c == '"') inStr = true;
                    else if (c == '{') ++depth;
                    else if (c == '}') {
                        --depth;
                        if (depth == 0) break;
                    }
                }
            }
            Post p = ParsePostObj(resp.substr(start, pos - start));
            if (p.id > 0) list.push_back(std::move(p));
        } else {
            ++pos;
        }
        SkipWs(resp, pos);
        if (pos < resp.size() && resp[pos] == ',') ++pos;
    }
    return list;
}

// ------------------------------------------------------------------ session persistence
inline std::wstring SessionPath(const std::wstring& baseDir) {
    return baseDir + L"\\kozmos\\state\\community-session.ini";
}

inline void EnsureStateDir(const std::wstring& baseDir) {
    CreateDirectoryW((baseDir + L"\\kozmos").c_str(), nullptr);
    CreateDirectoryW((baseDir + L"\\kozmos\\state").c_str(), nullptr);
}

inline std::string BytesToHexLocal(const BYTE* data, DWORD len) {
    static const char* kHex = "0123456789abcdef";
    std::string out;
    out.reserve(static_cast<size_t>(len) * 2);
    for (DWORD i = 0; i < len; ++i) {
        out.push_back(kHex[(data[i] >> 4) & 0xF]);
        out.push_back(kHex[data[i] & 0xF]);
    }
    return out;
}

inline bool HexToBytesLocal(const std::string& hex, std::vector<BYTE>& out) {
    if (hex.empty() || (hex.size() % 2) != 0) return false;
    out.resize(hex.size() / 2);
    auto nib = [](char c) -> int {
        if (c >= '0' && c <= '9') return c - '0';
        if (c >= 'a' && c <= 'f') return 10 + c - 'a';
        if (c >= 'A' && c <= 'F') return 10 + c - 'A';
        return -1;
    };
    for (size_t i = 0; i < out.size(); ++i) {
        int hi = nib(hex[i * 2]), lo = nib(hex[i * 2 + 1]);
        if (hi < 0 || lo < 0) return false;
        out[i] = static_cast<BYTE>((hi << 4) | lo);
    }
    return true;
}

inline void SaveSession();

inline void LoadSession(const std::wstring& baseDir) {
    S.baseDir = baseDir;
    std::wstring path = SessionPath(baseDir);
    HANDLE h = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return;
    DWORD sz = GetFileSize(h, nullptr);
    if (sz == INVALID_FILE_SIZE || sz == 0 || sz > 8192) {
        CloseHandle(h);
        return;
    }
    std::string raw(sz, '\0');
    DWORD rd = 0;
    ReadFile(h, &raw[0], sz, &rd, nullptr);
    CloseHandle(h);
    raw.resize(rd);

    auto getVal = [&](const char* k) -> std::string {
        std::string pref = std::string(k) + "=";
        size_t pos = 0;
        while (pos < raw.size()) {
            size_t nl = raw.find('\n', pos);
            std::string line = (nl == std::string::npos) ? raw.substr(pos) : raw.substr(pos, nl - pos);
            while (!line.empty() && (line.back() == '\r' || line.back() == ' ')) line.pop_back();
            if (line.compare(0, pref.size(), pref) == 0) return line.substr(pref.size());
            if (nl == std::string::npos) break;
            pos = nl + 1;
        }
        return "";
    };

    std::string tokRaw = getVal("token");
    std::string tok;
    bool migrateToDpapi = false;
    if (tokRaw.compare(0, 6, "dpapi:") == 0) {
        std::vector<BYTE> enc;
        if (HexToBytesLocal(tokRaw.substr(6), enc)) {
            DATA_BLOB inB{static_cast<DWORD>(enc.size()), enc.data()};
            DATA_BLOB outB{};
            if (CryptUnprotectData(&inB, nullptr, nullptr, nullptr, nullptr, CRYPTPROTECT_UI_FORBIDDEN, &outB)) {
                tok.assign(reinterpret_cast<const char*>(outB.pbData), outB.cbData);
                SecureZeroMemory(outB.pbData, outB.cbData);
                LocalFree(outB.pbData);
            }
        }
    } else if (tokRaw.size() >= 32) {
        tok = tokRaw;
        migrateToDpapi = true;
    }
    std::string usr = getVal("username");
    std::string rol = getVal("role");
    std::string col = getVal("avatarColor");
    if (tok.size() >= 32 && !usr.empty()) {
        S.token = Utf8ToWide(tok);
        S.username = Utf8ToWide(usr);
        S.role = rol.empty() ? L"member" : Utf8ToWide(rol);
        S.avatarColor = atoi(col.c_str());
        S.loggedIn = true;
        if (migrateToDpapi) SaveSession();
    }
}

inline void SaveSession() {
    if (S.baseDir.empty()) return;
    EnsureStateDir(S.baseDir);
    std::string tokUtf8 = WideToUtf8(S.token);
    std::string tokField;
    if (!tokUtf8.empty()) {
        DATA_BLOB inB{static_cast<DWORD>(tokUtf8.size()), reinterpret_cast<BYTE*>(const_cast<char*>(tokUtf8.data()))};
        DATA_BLOB outB{};
        if (CryptProtectData(&inB, L"KozmosToplulukSession", nullptr, nullptr, nullptr, CRYPTPROTECT_UI_FORBIDDEN, &outB)) {
            tokField = "dpapi:" + BytesToHexLocal(outB.pbData, outB.cbData);
            LocalFree(outB.pbData);
        } else {
            return;
        }
    }
    std::string out;
    out += "[session]\r\n";
    out += "token=" + tokField + "\r\n";
    out += "username=" + WideToUtf8(S.username) + "\r\n";
    out += "role=" + WideToUtf8(S.role) + "\r\n";
    out += "avatarColor=" + std::to_string(S.avatarColor) + "\r\n";
    std::wstring path = SessionPath(S.baseDir);
    HANDLE h = CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h != INVALID_HANDLE_VALUE) {
        DWORD wr = 0;
        WriteFile(h, out.data(), static_cast<DWORD>(out.size()), &wr, nullptr);
        CloseHandle(h);
    }
}

inline void ClearSession() {
    S.loggedIn = false;
    S.token.clear();
    S.username.clear();
    S.role.clear();
    S.avatarColor = 0;
    if (!S.baseDir.empty()) {
        DeleteFileW(SessionPath(S.baseDir).c_str());
    }
}

// ------------------------------------------------------------------ WinHTTP HTTPS helper
inline bool HttpJson(const wchar_t* method, const wchar_t* path,
                     const std::string& bodyUtf8, const std::string& bearerUtf8,
                     int& httpStatusOut, std::string& respOut, std::wstring& errOut) {
    httpStatusOut = 0;
    respOut.clear();
    errOut.clear();

    HINTERNET hSes = WinHttpOpen(L"KozmosLauncher/1.1", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY,
                                 WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (!hSes) {
        hSes = WinHttpOpen(L"KozmosLauncher/1.1", WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,
                           WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    }
    if (!hSes) {
        errOut = T(L"Ba\u011Flant\u0131 ba\u015Flat\u0131lamad\u0131.");
        return false;
    }
    WinHttpSetTimeouts(hSes, 10000, 10000, 10000, 10000);

    HINTERNET hCon = WinHttpConnect(hSes, kApiHost, INTERNET_DEFAULT_HTTPS_PORT, 0);
    if (!hCon) {
        WinHttpCloseHandle(hSes);
        errOut = T(L"Topluluk sunucusuna ula\u015F\u0131lamad\u0131.");
        return false;
    }

    HINTERNET hReq = WinHttpOpenRequest(hCon, method, path, nullptr, WINHTTP_NO_REFERER,
                                        WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE);
    if (!hReq) {
        WinHttpCloseHandle(hCon);
        WinHttpCloseHandle(hSes);
        errOut = T(L"\u0130stek olu\u015Fturulamad\u0131.");
        return false;
    }

    std::wstring hdrs = L"Accept: application/json\r\n";
    if (!bodyUtf8.empty()) hdrs += L"Content-Type: application/json; charset=utf-8\r\n";
    if (!bearerUtf8.empty()) hdrs += L"Authorization: Bearer " + Utf8ToWide(bearerUtf8) + L"\r\n";

    BOOL ok = WinHttpSendRequest(
        hReq, hdrs.c_str(), static_cast<DWORD>(hdrs.size()),
        bodyUtf8.empty() ? WINHTTP_NO_REQUEST_DATA : const_cast<char*>(bodyUtf8.data()),
        static_cast<DWORD>(bodyUtf8.size()),
        static_cast<DWORD>(bodyUtf8.size()), 0);
    if (ok) ok = WinHttpReceiveResponse(hReq, nullptr);
    if (!ok) {
        WinHttpCloseHandle(hReq);
        WinHttpCloseHandle(hCon);
        WinHttpCloseHandle(hSes);
        errOut = T(L"\u0130nternet ba\u011Flant\u0131s\u0131 kontrol edilsin (zaman a\u015F\u0131m\u0131).");
        return false;
    }

    DWORD stCode = 0, stSz = sizeof(stCode);
    WinHttpQueryHeaders(hReq, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                        WINHTTP_HEADER_NAME_BY_INDEX, &stCode, &stSz, WINHTTP_NO_HEADER_INDEX);
    httpStatusOut = static_cast<int>(stCode);

    DWORD avail = 0;
    while (WinHttpQueryDataAvailable(hReq, &avail) && avail > 0) {
        if (respOut.size() > 512 * 1024) break;
        size_t oldSz = respOut.size();
        respOut.resize(oldSz + avail);
        DWORD got = 0;
        if (!WinHttpReadData(hReq, &respOut[oldSz], avail, &got)) {
            respOut.resize(oldSz);
            break;
        }
        respOut.resize(oldSz + got);
    }

    WinHttpCloseHandle(hReq);
    WinHttpCloseHandle(hCon);
    WinHttpCloseHandle(hSes);
    return true;
}

inline std::wstring FormatAgo(long long createdAtSec) {
    if (createdAtSec <= 0) return L"";
    FILETIME ft{};
    GetSystemTimeAsFileTime(&ft);
    ULARGE_INTEGER ui{};
    ui.LowPart = ft.dwLowDateTime;
    ui.HighPart = ft.dwHighDateTime;
    long long nowSec = static_cast<long long>((ui.QuadPart / 10000000ULL) - 11644473600ULL);
    long long diff = nowSec - createdAtSec;
    if (diff < 60) return T(L"Az \u00F6nce");
    if (diff < 3600) return std::to_wstring(diff / 60) + T(L" dk \u00F6nce");
    if (diff < 86400) return std::to_wstring(diff / 3600) + T(L" sa \u00F6nce");
    return std::to_wstring(diff / 86400) + T(L" g\u00FCn \u00F6nce");
}

// ------------------------------------------------------------------ async workers
struct Job {
    HWND hwnd = nullptr;
    int op = 0;
    bool isRegister = false;
    std::string bearer;
    std::string username;
    std::string password;
    std::string body;
    std::string targetLang;
    long long postId = 0;
    long long replyId = 0;
};

static DWORD WINAPI WorkerProc(LPVOID param) {
    Job* job = static_cast<Job*>(param);
    Result* res = new Result();
    res->op = job->op;
    res->isRegister = job->isRegister;
    res->targetPostId = job->postId;
    res->targetReplyId = job->replyId;

    int st = 0;
    std::string resp;
    std::wstring netErr;

    if (job->op == OP_FEED) {
        if (!job->bearer.empty()) {
            int meSt = 0;
            std::string meResp;
            std::wstring meErr;
            if (HttpJson(L"GET", L"/api/me", "", job->bearer, meSt, meResp, meErr)) {
                if (meSt == 401) {
                    res->sessionExpired = true;
                } else if (meSt == 200 && ExtractJsonBool(meResp, "ok", false)) {
                    std::string uObj = ExtractJsonObject(meResp, "user");
                    if (!uObj.empty()) {
                        res->username = Utf8ToWide(ExtractJsonString(uObj, "username"));
                        res->role = Utf8ToWide(ExtractJsonString(uObj, "role"));
                        res->avatarColor = static_cast<int>(ExtractJsonInt(uObj, "avatarColor", 0));
                    }
                }
            }
        }
        std::string feedTok = res->sessionExpired ? "" : job->bearer;
        if (HttpJson(L"GET", L"/api/posts?limit=40", "", feedTok, st, resp, netErr)) {
            res->httpStatus = st;
            if (st == 200 && ExtractJsonBool(resp, "ok", false)) {
                res->ok = true;
                res->totalUsers = static_cast<int>(ExtractJsonInt(resp, "totalUsers", 0));
                res->totalPosts = static_cast<int>(ExtractJsonInt(resp, "totalPosts", 0));
                res->posts = ParsePostsArray(resp);
            } else {
                res->errorMsg = Utf8ToWide(ExtractJsonString(resp, "error"));
                if (res->errorMsg.empty()) res->errorMsg = T(L"Ak\u0131\u015F y\u00FCklenemedi.");
            }
        } else {
            res->errorMsg = netErr;
        }
    } else if (job->op == OP_AUTH) {
        std::string payload = "{\"username\":\"" + JsonEscape(job->username) + "\",\"password\":\"" + JsonEscape(job->password) + "\"}";
        const wchar_t* path = job->isRegister ? L"/api/register" : L"/api/login";
        if (HttpJson(L"POST", path, payload, "", st, resp, netErr)) {
            res->httpStatus = st;
            if ((st == 200 || st == 201) && ExtractJsonBool(resp, "ok", false)) {
                res->ok = true;
                res->token = Utf8ToWide(ExtractJsonString(resp, "token"));
                std::string uObj = ExtractJsonObject(resp, "user");
                res->username = Utf8ToWide(ExtractJsonString(uObj, "username"));
                res->role = Utf8ToWide(ExtractJsonString(uObj, "role"));
                res->avatarColor = static_cast<int>(ExtractJsonInt(uObj, "avatarColor", 0));
            } else {
                res->errorMsg = Utf8ToWide(ExtractJsonString(resp, "error"));
                if (res->errorMsg.empty()) res->errorMsg = T(L"Giri\u015F i\u015Flemi ba\u015Far\u0131s\u0131z.");
            }
        } else {
            res->errorMsg = netErr;
        }
    } else if (job->op == OP_POST) {
        std::string payload = "{\"body\":\"" + JsonEscape(job->body) + "\"}";
        if (HttpJson(L"POST", L"/api/posts", payload, job->bearer, st, resp, netErr)) {
            res->httpStatus = st;
            if (st == 201 && ExtractJsonBool(resp, "ok", false)) {
                res->ok = true;
                res->createdPost = ParsePostObj(ExtractJsonObject(resp, "post"));
            } else {
                if (st == 401) res->sessionExpired = true;
                res->errorMsg = Utf8ToWide(ExtractJsonString(resp, "error"));
                if (res->errorMsg.empty()) res->errorMsg = T(L"Mesaj g\u00F6nderilemedi.");
            }
        } else {
            res->errorMsg = netErr;
        }
    } else if (job->op == OP_LIKE) {
        wchar_t path[96]{};
        swprintf(path, 96, L"/api/posts/%lld/like", job->postId);
        if (HttpJson(L"POST", path, "{}", job->bearer, st, resp, netErr)) {
            res->httpStatus = st;
            if (st == 200 && ExtractJsonBool(resp, "ok", false)) {
                res->ok = true;
                res->likes = static_cast<int>(ExtractJsonInt(resp, "likes", 0));
                res->likedByMe = ExtractJsonBool(resp, "likedByMe", false);
            } else {
                if (st == 401) res->sessionExpired = true;
                res->errorMsg = Utf8ToWide(ExtractJsonString(resp, "error"));
                if (res->errorMsg.empty()) res->errorMsg = T(L"Be\u011Feni i\u015Flemi ba\u015Far\u0131s\u0131z.");
            }
        } else {
            res->errorMsg = netErr;
        }
    } else if (job->op == OP_DELETE) {
        wchar_t path[96]{};
        swprintf(path, 96, L"/api/posts/%lld", job->postId);
        if (HttpJson(L"DELETE", path, "", job->bearer, st, resp, netErr)) {
            res->httpStatus = st;
            if (st == 200 && ExtractJsonBool(resp, "ok", false)) {
                res->ok = true;
            } else {
                if (st == 401) res->sessionExpired = true;
                res->errorMsg = Utf8ToWide(ExtractJsonString(resp, "error"));
                if (res->errorMsg.empty()) res->errorMsg = T(L"Mesaj silinemedi.");
            }
        } else {
            res->errorMsg = netErr;
        }
    } else if (job->op == OP_REPLY) {
        wchar_t path[96]{};
        swprintf(path, 96, L"/api/posts/%lld/replies", job->postId);
        std::string payload = "{\"body\":\"" + JsonEscape(job->body) + "\"}";
        if (HttpJson(L"POST", path, payload, job->bearer, st, resp, netErr)) {
            res->httpStatus = st;
            if (st == 201 && ExtractJsonBool(resp, "ok", false)) {
                res->ok = true;
                res->createdReply = ParseReplyObj(ExtractJsonObject(resp, "reply"));
            } else {
                if (st == 401) res->sessionExpired = true;
                res->errorMsg = Utf8ToWide(ExtractJsonString(resp, "error"));
                if (res->errorMsg.empty()) res->errorMsg = T(L"Yan\u0131t g\u00F6nderilemedi.");
            }
        } else {
            res->errorMsg = netErr;
        }
    } else if (job->op == OP_DELETE_REPLY) {
        wchar_t path[96]{};
        swprintf(path, 96, L"/api/replies/%lld", job->replyId);
        if (HttpJson(L"DELETE", path, "", job->bearer, st, resp, netErr)) {
            res->httpStatus = st;
            if (st == 200 && ExtractJsonBool(resp, "ok", false)) {
                res->ok = true;
            } else {
                if (st == 401) res->sessionExpired = true;
                res->errorMsg = Utf8ToWide(ExtractJsonString(resp, "error"));
                if (res->errorMsg.empty()) res->errorMsg = T(L"Yan\u0131t silinemedi.");
            }
        } else {
            res->errorMsg = netErr;
        }
    } else if (job->op == OP_LOGOUT) {
        HttpJson(L"POST", L"/api/logout", "{}", job->bearer, st, resp, netErr);
        res->ok = true;
    } else if (job->op == OP_TRANSLATE) {
        std::string payload = "{\"postId\":" + std::to_string(job->postId) +
                              ",\"targetLang\":\"" + JsonEscape(job->targetLang) + "\"}";
        res->dstLang = Utf8ToWide(job->targetLang);
        if (HttpJson(L"POST", L"/api/translate", payload, job->bearer, st, resp, netErr)) {
            res->httpStatus = st;
            if (st == 200 && ExtractJsonBool(resp, "ok", false)) {
                res->ok = true;
                res->translatedBody = Utf8ToWide(ExtractJsonString(resp, "translated"));
                res->srcLang = Utf8ToWide(ExtractJsonString(resp, "sourceLang"));
                std::string tl = ExtractJsonString(resp, "targetLang");
                if (!tl.empty()) res->dstLang = Utf8ToWide(tl);
                res->sameLang = ExtractJsonBool(resp, "sameLang", false);
            } else {
                res->errorMsg = Utf8ToWide(ExtractJsonString(resp, "error"));
                if (res->errorMsg.empty()) res->errorMsg = T(L"\u00C7eviri yap\u0131lamad\u0131.");
            }
        } else {
            res->errorMsg = netErr;
        }
    }

    HWND hTarget = job->hwnd;
    delete job;
    if (hTarget && IsWindow(hTarget)) {
        PostMessageW(hTarget, WM_KZ_COM_DONE, static_cast<WPARAM>(res->op), reinterpret_cast<LPARAM>(res));
    } else {
        delete res;
    }
    return 0;
}

inline void SpawnJob(Job* j) {
    HANDLE ht = CreateThread(nullptr, 0, WorkerProc, j, 0, nullptr);
    if (ht) CloseHandle(ht);
    else delete j;
}

inline void StartFetchFeed(HWND hwnd) {
    if (S.loading) return;
    S.loading = true;
    Job* j = new Job();
    j->hwnd = hwnd;
    j->op = OP_FEED;
    j->bearer = S.loggedIn ? WideToUtf8(S.token) : "";
    SpawnJob(j);
}

inline void StartAuth(HWND hwnd) {
    if (S.busy) return;
    if (S.inUser.size() < 3 || S.inPass.size() < 6) {
        S.statusMsg = S.inUser.size() < 3
            ? T(L"Kullan\u0131c\u0131 ad\u0131 en az 3 karakter olmal\u0131.")
            : T(L"\u015Eifre en az 6 karakter olmal\u0131.");
        S.statusIsErr = true;
        return;
    }
    S.busy = true;
    S.statusMsg = S.regMode ? T(L"Hesap olu\u015Fturuluyor...") : T(L"Giri\u015F yap\u0131l\u0131yor...");
    S.statusIsErr = false;
    Job* j = new Job();
    j->hwnd = hwnd;
    j->op = OP_AUTH;
    j->isRegister = S.regMode;
    j->username = WideToUtf8(S.inUser);
    j->password = WideToUtf8(S.inPass);
    SpawnJob(j);
}

inline void StartPost(HWND hwnd) {
    if (S.busy || !S.loggedIn) return;
    std::wstring trimmed = S.inPost;
    while (!trimmed.empty() && trimmed.front() == L' ') trimmed.erase(trimmed.begin());
    while (!trimmed.empty() && trimmed.back() == L' ') trimmed.pop_back();
    if (trimmed.empty()) {
        S.statusMsg = T(L"Bo\u015F mesaj payla\u015F\u0131lamaz.");
        S.statusIsErr = true;
        return;
    }
    S.busy = true;
    S.statusMsg = T(L"Payla\u015F\u0131l\u0131yor...");
    S.statusIsErr = false;
    Job* j = new Job();
    j->hwnd = hwnd;
    j->op = OP_POST;
    j->bearer = WideToUtf8(S.token);
    j->body = WideToUtf8(trimmed);
    SpawnJob(j);
}

inline void StartToggleLike(HWND hwnd, long long postId) {
    if (!S.loggedIn || S.busy) return;
    S.busy = true;
    Job* j = new Job();
    j->hwnd = hwnd;
    j->op = OP_LIKE;
    j->bearer = WideToUtf8(S.token);
    j->postId = postId;
    SpawnJob(j);
}

inline void StartDeletePost(HWND hwnd, long long postId) {
    if (!S.loggedIn || S.busy) return;
    S.busy = true;
    Job* j = new Job();
    j->hwnd = hwnd;
    j->op = OP_DELETE;
    j->bearer = WideToUtf8(S.token);
    j->postId = postId;
    SpawnJob(j);
}

inline void StartReply(HWND hwnd, long long postId) {
    if (S.busy || !S.loggedIn || postId <= 0) return;
    std::wstring trimmed = S.inReply;
    while (!trimmed.empty() && trimmed.front() == L' ') trimmed.erase(trimmed.begin());
    while (!trimmed.empty() && trimmed.back() == L' ') trimmed.pop_back();
    if (trimmed.empty()) {
        S.statusMsg = T(L"Bo\u015F yan\u0131t g\u00F6nderilemez.");
        S.statusIsErr = true;
        return;
    }
    S.busy = true;
    S.statusMsg = T(L"Yan\u0131t g\u00F6nderiliyor...");
    S.statusIsErr = false;
    Job* j = new Job();
    j->hwnd = hwnd;
    j->op = OP_REPLY;
    j->bearer = WideToUtf8(S.token);
    j->postId = postId;
    j->body = WideToUtf8(trimmed);
    SpawnJob(j);
}

inline void StartDeleteReply(HWND hwnd, long long replyId, long long postId) {
    if (!S.loggedIn || S.busy || replyId <= 0) return;
    S.busy = true;
    Job* j = new Job();
    j->hwnd = hwnd;
    j->op = OP_DELETE_REPLY;
    j->bearer = WideToUtf8(S.token);
    j->replyId = replyId;
    j->postId = postId;
    SpawnJob(j);
}

inline void StartLogout(HWND hwnd) {
    std::string oldTok = WideToUtf8(S.token);
    ClearSession();
    S.inPost.clear();
    S.inReply.clear();
    S.replyTargetPostId = 0;
    S.focusField = 0;
    S.statusMsg = T(L"\u00C7\u0131k\u0131\u015F yap\u0131ld\u0131.");
    S.statusIsErr = false;
    for (auto& p : S.posts) {
        p.likedByMe = false;
        p.mine = false;
        for (auto& r : p.replies) r.mine = false;
    }
    if (!oldTok.empty()) {
        Job* j = new Job();
        j->hwnd = hwnd;
        j->op = OP_LOGOUT;
        j->bearer = oldTok;
        SpawnJob(j);
    }
}

inline void StartTranslatePost(HWND hwnd, long long postId, const std::string& targetLang) {
    std::string tl = targetLang.substr(0, 2);
    for (auto& c : tl) c = static_cast<char>(tolower(static_cast<unsigned char>(c)));
    if (tl.empty()) tl = "en";
    for (auto& p : S.posts) {
        if (p.id != postId) continue;
        if (p.translating) return;
        if (p.showTranslated) {
            p.showTranslated = false;
            return;
        }
        if (!p.translatedBody.empty() && p.translatedTo == Utf8ToWide(tl)) {
            p.showTranslated = !p.sameLang;
            return;
        }
        p.translating = true;
        Job* j = new Job();
        j->hwnd = hwnd;
        j->op = OP_TRANSLATE;
        j->bearer = S.loggedIn ? WideToUtf8(S.token) : "";
        j->postId = postId;
        j->targetLang = tl;
        SpawnJob(j);
        return;
    }
}

inline std::wstring HandleResult(HWND hwnd, Result* res) {
    if (!res) return L"";
    std::wstring toast;

    if (res->op == OP_FEED) {
        S.loading = false;
        S.fetchedOnce = true;
        S.lastFetchTick = GetTickCount64();
        if (res->sessionExpired) {
            ClearSession();
            S.statusMsg = T(L"Oturum s\u00FCresi doldu, tekrar giri\u015F yap.");
            S.statusIsErr = true;
        } else if (!res->username.empty() && S.loggedIn) {
            S.username = res->username;
            S.role = res->role;
            S.avatarColor = res->avatarColor;
        }
        if (res->ok) {
            S.totalUsers = res->totalUsers;
            S.totalPosts = res->totalPosts;
            S.posts = std::move(res->posts);
        } else if (!res->errorMsg.empty()) {
            S.statusMsg = res->errorMsg;
            S.statusIsErr = true;
            toast = res->errorMsg;
        }
    } else if (res->op == OP_AUTH) {
        S.busy = false;
        if (res->ok && !res->token.empty()) {
            S.loggedIn = true;
            S.token = res->token;
            S.username = res->username;
            S.role = res->role.empty() ? L"member" : res->role;
            S.avatarColor = res->avatarColor;
            S.inPass.clear();
            S.focusField = 3;
            S.statusMsg.clear();
            S.statusIsErr = false;
            SaveSession();
            toast = res->isRegister ? T(L"Hesap olu\u015Fturuldu \u2714") : (std::wstring(T(L"Ho\u015F geldin, @")) + S.username);
            StartFetchFeed(hwnd);
        } else {
            S.statusMsg = res->errorMsg;
            S.statusIsErr = true;
            toast = res->errorMsg;
        }
    } else if (res->op == OP_POST) {
        S.busy = false;
        if (res->sessionExpired) {
            ClearSession();
            S.statusMsg = T(L"Oturum ge\u00E7ersiz, tekrar giri\u015F yap.");
            S.statusIsErr = true;
            toast = S.statusMsg;
        } else if (res->ok && res->createdPost.id > 0) {
            S.inPost.clear();
            S.posts.insert(S.posts.begin(), res->createdPost);
            S.totalPosts += 1;
            S.scrollY = 0;
            S.statusMsg = T(L"Mesaj payla\u015F\u0131ld\u0131 \u2714");
            S.statusIsErr = false;
            toast = S.statusMsg;
        } else {
            S.statusMsg = res->errorMsg;
            S.statusIsErr = true;
            toast = res->errorMsg;
        }
    } else if (res->op == OP_LIKE) {
        S.busy = false;
        if (res->sessionExpired) {
            ClearSession();
            toast = T(L"Oturum ge\u00E7ersiz, tekrar giri\u015F yap.");
        } else if (res->ok) {
            for (auto& p : S.posts) {
                if (p.id == res->targetPostId) {
                    p.likes = res->likes;
                    p.likedByMe = res->likedByMe;
                    break;
                }
            }
        } else if (!res->errorMsg.empty()) {
            toast = res->errorMsg;
        }
    } else if (res->op == OP_DELETE) {
        S.busy = false;
        if (res->sessionExpired) {
            ClearSession();
            toast = T(L"Oturum ge\u00E7ersiz, tekrar giri\u015F yap.");
        } else if (res->ok) {
            S.posts.erase(
                std::remove_if(S.posts.begin(), S.posts.end(),
                               [&](const Post& p) { return p.id == res->targetPostId; }),
                S.posts.end());
            if (S.replyTargetPostId == res->targetPostId) {
                S.replyTargetPostId = 0;
                S.inReply.clear();
                if (S.focusField == 4) S.focusField = 0;
            }
            if (S.totalPosts > 0) S.totalPosts -= 1;
            toast = T(L"Mesaj silindi");
        } else if (!res->errorMsg.empty()) {
            toast = res->errorMsg;
        }
    } else if (res->op == OP_REPLY) {
        S.busy = false;
        if (res->sessionExpired) {
            ClearSession();
            S.replyTargetPostId = 0;
            S.inReply.clear();
            S.statusMsg = T(L"Oturum ge\u00E7ersiz, tekrar giri\u015F yap.");
            S.statusIsErr = true;
            toast = S.statusMsg;
        } else if (res->ok && res->createdReply.id > 0) {
            S.inReply.clear();
            S.replyTargetPostId = 0;
            if (S.focusField == 4) S.focusField = 0;
            for (auto& p : S.posts) {
                if (p.id == res->targetPostId) {
                    p.replies.push_back(res->createdReply);
                    break;
                }
            }
            S.statusMsg = T(L"Yan\u0131t g\u00F6nderildi \u2714");
            S.statusIsErr = false;
            toast = S.statusMsg;
        } else {
            S.statusMsg = res->errorMsg;
            S.statusIsErr = true;
            toast = res->errorMsg;
        }
    } else if (res->op == OP_DELETE_REPLY) {
        S.busy = false;
        if (res->sessionExpired) {
            ClearSession();
            toast = T(L"Oturum ge\u00E7ersiz, tekrar giri\u015F yap.");
        } else if (res->ok) {
            for (auto& p : S.posts) {
                if (p.id == res->targetPostId || res->targetPostId == 0) {
                    p.replies.erase(
                        std::remove_if(p.replies.begin(), p.replies.end(),
                                       [&](const Reply& r) { return r.id == res->targetReplyId; }),
                        p.replies.end());
                }
            }
            toast = T(L"Yan\u0131t silindi");
        } else if (!res->errorMsg.empty()) {
            toast = res->errorMsg;
        }
    } else if (res->op == OP_TRANSLATE) {
        for (auto& p : S.posts) {
            if (p.id != res->targetPostId) continue;
            p.translating = false;
            if (res->ok) {
                p.translatedBody = res->translatedBody;
                p.translatedFrom = res->srcLang;
                p.translatedTo = res->dstLang;
                p.sameLang = res->sameLang;
                if (res->sameLang) {
                    p.showTranslated = false;
                    toast = T(L"Bu mesaj zaten se\u00E7ili dilde.");
                } else {
                    p.showTranslated = !res->translatedBody.empty();
                }
            } else if (!res->errorMsg.empty()) {
                toast = res->errorMsg;
            }
            break;
        }
    }
    return toast;
}

inline void AppendClipboardTo(HWND hwnd, std::wstring& dst, size_t maxLen) {
    if (!OpenClipboard(hwnd)) return;
    HANDLE hData = GetClipboardData(CF_UNICODETEXT);
    if (hData) {
        const wchar_t* txt = static_cast<const wchar_t*>(GlobalLock(hData));
        if (txt) {
            for (size_t i = 0; txt[i] != 0 && dst.size() < maxLen; ++i) {
                wchar_t c = txt[i];
                if (c == L'\r' || c == L'\n' || c == L'\t') c = L' ';
                if (c >= 32) dst.push_back(c);
            }
            GlobalUnlock(hData);
        }
    }
    CloseClipboard();
}

}  // namespace kzcom
