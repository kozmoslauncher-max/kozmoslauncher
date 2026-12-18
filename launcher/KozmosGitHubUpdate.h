// KozmosGitHubUpdate.h - GitHub Releases uzerinden tek tikla guncelleme ve SHA-256 dogrulama
#pragma once
#include <windows.h>
#include <winhttp.h>
#include <bcrypt.h>
#include <algorithm>
#include <cctype>
#include <cstdio>
#include <string>
#include <vector>

namespace kzgh {

static constexpr const char* kGithubRepo = "kozmoslauncher-max/kozmoslauncher";

using ProgressFn = void(*)(int pct, unsigned long long doneBytes, unsigned long long totalBytes, const char* phase, void* ctx);

struct ReleaseInfo {
    bool ok = false;
    bool updateAvailable = false;
    std::string tag;
    std::string version;
    std::string releaseUrl;
    std::string zipUrl;
    std::string sumsUrl;
    std::string error;
};

inline std::wstring Utf8ToWide(const std::string& s) {
    if (s.empty()) return L"";
    int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), nullptr, 0);
    std::wstring w(n, 0);
    MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), &w[0], n);
    return w;
}

inline std::string WideToUtf8(const std::wstring& w) {
    if (w.empty()) return "";
    int n = WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), nullptr, 0, nullptr, nullptr);
    std::string s(n, 0);
    WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), &s[0], n, nullptr, nullptr);
    return s;
}

inline std::string ToLower(std::string s) {
    for (auto& c : s) c = (char)tolower((unsigned char)c);
    return s;
}

inline std::string Trim(std::string s) {
    while (!s.empty() && (s.back() == ' ' || s.back() == '\t' || s.back() == '\r' || s.back() == '\n')) s.pop_back();
    size_t i = 0;
    while (i < s.size() && (s[i] == ' ' || s[i] == '\t' || s[i] == '\r' || s[i] == '\n')) ++i;
    return s.substr(i);
}

inline std::string CleanTagVersion(std::string s) {
    s = Trim(s);
    if (!s.empty() && (s[0] == 'v' || s[0] == 'V')) s.erase(0, 1);
    return s;
}

inline std::vector<unsigned long long> ExtractNums(const std::string& v) {
    std::vector<unsigned long long> nums;
    size_t i = 0;
    while (i < v.size()) {
        if (isdigit((unsigned char)v[i])) {
            unsigned long long val = 0;
            while (i < v.size() && isdigit((unsigned char)v[i])) {
                val = val * 10 + (unsigned long long)(v[i] - '0');
                ++i;
            }
            nums.push_back(val);
        } else {
            ++i;
        }
    }
    return nums;
}

// Surum karsilastirma: remote > installed ise true (dusurme engellenir)
inline bool IsNewerVersion(const std::string& installedRaw, const std::string& remoteRaw) {
    std::string inst = CleanTagVersion(installedRaw);
    std::string rem = CleanTagVersion(remoteRaw);
    if (rem.empty()) return false;
    if (inst.empty()) return true;
    if (ToLower(inst) == ToLower(rem)) return false;

    std::vector<unsigned long long> a = ExtractNums(inst);
    std::vector<unsigned long long> b = ExtractNums(rem);
    size_t n = (std::max)(a.size(), b.size());
    if (n == 0) return ToLower(rem) != ToLower(inst);
    for (size_t i = 0; i < n; ++i) {
        unsigned long long va = i < a.size() ? a[i] : 0;
        unsigned long long vb = i < b.size() ? b[i] : 0;
        if (vb != va) return vb > va;
    }
    return false;
}

inline std::string Sha256File(const std::wstring& path) {
    HANDLE h = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_FLAG_SEQUENTIAL_SCAN, nullptr);
    if (h == INVALID_HANDLE_VALUE) return "";
    BCRYPT_ALG_HANDLE alg = nullptr;
    BCRYPT_HASH_HANDLE hh = nullptr;
    std::string hex;
    if (BCryptOpenAlgorithmProvider(&alg, BCRYPT_SHA256_ALGORITHM, nullptr, 0) == 0) {
        if (BCryptCreateHash(alg, &hh, nullptr, 0, nullptr, 0, 0) == 0) {
            std::vector<unsigned char> buf(65536);
            DWORD rd = 0;
            bool ok = true;
            while (ReadFile(h, buf.data(), (DWORD)buf.size(), &rd, nullptr)) {
                if (rd == 0) break;
                if (BCryptHashData(hh, buf.data(), rd, 0) != 0) { ok = false; break; }
            }
            unsigned char out[32];
            if (ok && BCryptFinishHash(hh, out, 32, 0) == 0) {
                static const char* hx = "0123456789abcdef";
                for (unsigned char b : out) { hex += hx[b >> 4]; hex += hx[b & 15]; }
            }
            BCryptDestroyHash(hh);
        }
        BCryptCloseAlgorithmProvider(alg, 0);
    }
    CloseHandle(h);
    return hex;
}

// WinHTTP uzerinden HTTPS GET / dosya indirme (301/302/307/308 yonlendirmelerini izler)
inline bool HttpFetch(const std::wstring& initialUrl, std::string* outBody, const std::wstring& destFile,
                      unsigned long long maxBytes, std::string& errOut, bool acceptJson = false,
                      ProgressFn cb = nullptr, void* cbCtx = nullptr, int pctStart = 0, int pctEnd = 70) {
    std::wstring curUrl = initialUrl;
    HINTERNET hSes = WinHttpOpen(L"KozmosLauncher/1.0", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY,
                                 WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (!hSes) {
        hSes = WinHttpOpen(L"KozmosLauncher/1.0", WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,
                           WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    }
    if (!hSes) {
        errOut = "WinHttpOpen basarisiz";
        return false;
    }
    struct SesGuard { HINTERNET h; ~SesGuard() { if (h) WinHttpCloseHandle(h); } } sg{hSes};
    WinHttpSetTimeouts(hSes, 8000, 10000, 15000, 60000);

    for (int hop = 0; hop < 8; ++hop) {
        URL_COMPONENTS uc{};
        uc.dwStructSize = sizeof(uc);
        wchar_t host[256]{};
        wchar_t path[2048]{};
        uc.lpszHostName = host;
        uc.dwHostNameLength = 256;
        uc.lpszUrlPath = path;
        uc.dwUrlPathLength = 2048;
        if (!WinHttpCrackUrl(curUrl.c_str(), (DWORD)curUrl.size(), 0, &uc)) {
            errOut = "Gecersiz URL";
            return false;
        }
        if (uc.nScheme != INTERNET_SCHEME_HTTPS && uc.nScheme != INTERNET_SCHEME_HTTP) {
            errOut = "Desteklenmeyen protokol";
            return false;
        }
        HINTERNET hCon = WinHttpConnect(hSes, host, uc.nPort, 0);
        if (!hCon) { errOut = "Sunucuya baglanilamadi"; return false; }
        struct ConGuard { HINTERNET h; ~ConGuard() { if (h) WinHttpCloseHandle(h); } } cg{hCon};

        DWORD flags = (uc.nScheme == INTERNET_SCHEME_HTTPS) ? WINHTTP_FLAG_SECURE : 0;
        const wchar_t* wp = (path[0] != 0) ? path : L"/";
        HINTERNET hReq = WinHttpOpenRequest(hCon, L"GET", wp, nullptr, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, flags);
        if (!hReq) { errOut = "Istek acilamadi"; return false; }
        struct ReqGuard { HINTERNET h; ~ReqGuard() { if (h) WinHttpCloseHandle(h); } } rg{hReq};

        DWORD disRedir = WINHTTP_DISABLE_REDIRECTS;
        WinHttpSetOption(hReq, WINHTTP_OPTION_DISABLE_FEATURE, &disRedir, sizeof(disRedir));

        std::wstring hdrs;
        if (acceptJson && ToLower(WideToUtf8(host)).find("api.github.com") != std::string::npos) {
            hdrs += L"Accept: application/vnd.github+json\r\n";
        }
        if (!hdrs.empty()) {
            WinHttpAddRequestHeaders(hReq, hdrs.c_str(), (DWORD)hdrs.size(), WINHTTP_ADDREQ_FLAG_ADD);
        }

        if (!WinHttpSendRequest(hReq, WINHTTP_NO_ADDITIONAL_HEADERS, 0, WINHTTP_NO_REQUEST_DATA, 0, 0, 0) ||
            !WinHttpReceiveResponse(hReq, nullptr)) {
            errOut = "Baglanti zaman asimi veya ag hatasi";
            return false;
        }

        DWORD status = 0, ssz = sizeof(status);
        WinHttpQueryHeaders(hReq, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                            WINHTTP_HEADER_NAME_BY_INDEX, &status, &ssz, WINHTTP_NO_HEADER_INDEX);

        if (status == 301 || status == 302 || status == 303 || status == 307 || status == 308) {
            DWORD lsz = 0;
            WinHttpQueryHeaders(hReq, WINHTTP_QUERY_LOCATION, WINHTTP_HEADER_NAME_BY_INDEX, nullptr, &lsz, WINHTTP_NO_HEADER_INDEX);
            if (GetLastError() == ERROR_INSUFFICIENT_BUFFER && lsz > 0) {
                std::wstring loc(lsz / sizeof(wchar_t), 0);
                if (WinHttpQueryHeaders(hReq, WINHTTP_QUERY_LOCATION, WINHTTP_HEADER_NAME_BY_INDEX, &loc[0], &lsz, WINHTTP_NO_HEADER_INDEX)) {
                    while (!loc.empty() && loc.back() == 0) loc.pop_back();
                    if (!loc.empty()) {
                        curUrl = loc;
                        continue;
                    }
                }
            }
            errOut = "Yonlendirme adresi okunamadi";
            return false;
        }

        if (status < 200 || status >= 300) {
            char b[48];
            sprintf_s(b, "HTTP %lu", (unsigned long)status);
            errOut = b;
            return false;
        }

        HANDLE hFile = INVALID_HANDLE_VALUE;
        std::wstring partPath;
        if (!destFile.empty()) {
            partPath = destFile + L".part";
            hFile = CreateFileW(partPath.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
            if (hFile == INVALID_HANDLE_VALUE) {
                errOut = "Hedef dosya olusturulamadi";
                return false;
            }
        }
        if (outBody) outBody->clear();

        unsigned long long contentLen = 0;
        {
            wchar_t clBuf[64]{};
            DWORD clSz = sizeof(clBuf);
            if (WinHttpQueryHeaders(hReq, WINHTTP_QUERY_CONTENT_LENGTH, WINHTTP_HEADER_NAME_BY_INDEX, clBuf, &clSz, WINHTTP_NO_HEADER_INDEX)) {
                contentLen = _wcstoui64(clBuf, nullptr, 10);
            }
        }
        unsigned long long total = 0;
        ULONGLONG lastCbTick = 0;
        if (cb) cb(pctStart, 0, contentLen, "download", cbCtx);
        std::vector<char> chunk(65536);
        bool ioOk = true;
        while (true) {
            DWORD avail = 0;
            if (!WinHttpQueryDataAvailable(hReq, &avail)) { ioOk = false; break; }
            if (avail == 0) break;
            DWORD toRead = (DWORD)(std::min)((unsigned long long)avail, (unsigned long long)chunk.size());
            DWORD got = 0;
            if (!WinHttpReadData(hReq, chunk.data(), toRead, &got)) { ioOk = false; break; }
            if (got == 0) break;
            total += got;
            if (total > maxBytes) {
                ioOk = false;
                errOut = "Dosya boyutu siniri asildi";
                break;
            }
            if (hFile != INVALID_HANDLE_VALUE) {
                DWORD wr = 0;
                if (!WriteFile(hFile, chunk.data(), got, &wr, nullptr) || wr != got) {
                    ioOk = false;
                    errOut = "Diske yazma hatasi";
                    break;
                }
            } else if (outBody) {
                outBody->append(chunk.data(), got);
            }
            if (cb && contentLen > 0) {
                ULONGLONG nowTick = GetTickCount64();
                if (nowTick - lastCbTick >= 80 || total >= contentLen) {
                    lastCbTick = nowTick;
                    unsigned long long span = static_cast<unsigned long long>((std::max)(0, pctEnd - pctStart));
                    int pct = pctStart + static_cast<int>((std::min)(span, (total * span) / contentLen));
                    cb(pct, total, contentLen, "download", cbCtx);
                }
            }
        }

        if (hFile != INVALID_HANDLE_VALUE) {
            CloseHandle(hFile);
            if (!ioOk) {
                DeleteFileW(partPath.c_str());
                return false;
            }
            if (!MoveFileExW(partPath.c_str(), destFile.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
                DeleteFileW(partPath.c_str());
                errOut = "Indirilen dosya tasinamadi";
                return false;
            }
        }
        if (!ioOk) {
            if (errOut.empty()) errOut = "Indirme yarida kesildi";
            return false;
        }
        return true;
    }

    errOut = "Cok fazla yonlendirme";
    return false;
}

// GitHub API JSON ayrıştırıcı: yalnizca kok "tag_name", "html_url" ve "assets" dizisini okur
inline bool ParseJsonString(const std::string& s, size_t& i, std::string& out) {
    if (i >= s.size() || s[i] != '"') return false;
    ++i;
    out.clear();
    while (i < s.size()) {
        char c = s[i++];
        if (c == '"') return true;
        if (c == '\\' && i < s.size()) {
            char e = s[i++];
            switch (e) {
            case '"': case '\\': case '/': out.push_back(e); break;
            case 'n': out.push_back('\n'); break;
            case 'r': out.push_back('\r'); break;
            case 't': out.push_back('\t'); break;
            default: out.push_back(e); break;
            }
        } else {
            out.push_back(c);
        }
    }
    return false;
}

inline void SkipWs(const std::string& s, size_t& i) {
    while (i < s.size() && (s[i] == ' ' || s[i] == '\t' || s[i] == '\r' || s[i] == '\n')) ++i;
}

inline void ParseLatestReleaseJson(const std::string& json, ReleaseInfo& info) {
    int braceDepth = 0;
    int bracketDepth = 0;
    bool inAssets = false;
    int assetsBracketDepth = -1;
    std::string pendingKey;
    std::string curAssetName;
    std::string curAssetUrl;

    size_t i = 0;
    while (i < json.size()) {
        SkipWs(json, i);
        if (i >= json.size()) break;
        char c = json[i];
        if (c == '"') {
            std::string str;
            if (!ParseJsonString(json, i, str)) break;
            SkipWs(json, i);
            if (i < json.size() && json[i] == ':') {
                pendingKey = str;
                ++i;
            } else {
                if (braceDepth == 1 && !inAssets) {
                    if (pendingKey == "tag_name" && info.tag.empty()) info.tag = str;
                    else if (pendingKey == "html_url" && info.releaseUrl.empty()) info.releaseUrl = str;
                } else if (inAssets && braceDepth == 2) {
                    if (pendingKey == "name") curAssetName = str;
                    else if (pendingKey == "browser_download_url") curAssetUrl = str;
                }
                pendingKey.clear();
            }
        } else if (c == '{') {
            ++braceDepth;
            if (inAssets && braceDepth == 2) {
                curAssetName.clear();
                curAssetUrl.clear();
            }
            pendingKey.clear();
            ++i;
        } else if (c == '}') {
            if (inAssets && braceDepth == 2 && !curAssetName.empty() && !curAssetUrl.empty()) {
                std::string low = ToLower(curAssetName);
                if (low == "kozmosupdate.zip") info.zipUrl = curAssetUrl;
                else if (low == "sha256sums.txt") info.sumsUrl = curAssetUrl;
            }
            if (braceDepth > 0) --braceDepth;
            pendingKey.clear();
            ++i;
        } else if (c == '[') {
            ++bracketDepth;
            if (braceDepth == 1 && pendingKey == "assets") {
                inAssets = true;
                assetsBracketDepth = bracketDepth;
            }
            pendingKey.clear();
            ++i;
        } else if (c == ']') {
            if (inAssets && bracketDepth == assetsBracketDepth) {
                inAssets = false;
                assetsBracketDepth = -1;
            }
            if (bracketDepth > 0) --bracketDepth;
            pendingKey.clear();
            ++i;
        } else {
            if (c == ',') pendingKey.clear();
            ++i;
        }
    }
    info.version = CleanTagVersion(info.tag);
}

inline ReleaseInfo CheckLatest(const std::string& installedVersion) {
    ReleaseInfo info;
    std::string apiUrl = std::string("https://api.github.com/repos/") + kGithubRepo + "/releases/latest";
    std::string body, err;
    if (!HttpFetch(Utf8ToWide(apiUrl), &body, L"", 4uLL * 1024 * 1024, err, true)) {
        info.error = err;
        return info;
    }
    ParseLatestReleaseJson(body, info);
    if (info.tag.empty()) {
        info.error = "Surum etiketi okunamadi";
        return info;
    }
    info.ok = true;
    info.updateAvailable = IsNewerVersion(installedVersion, info.version);
    return info;
}

inline bool FindExpectedSha256(const std::string& sumsText, const std::string& targetFileLower, std::string& hexOut) {
    size_t a = 0;
    while (a < sumsText.size()) {
        size_t b = sumsText.find('\n', a);
        if (b == std::string::npos) b = sumsText.size();
        std::string line = Trim(sumsText.substr(a, b - a));
        a = b + 1;
        if (line.empty() || line[0] == '#') continue;
        if (line.size() < 66) continue;
        std::string h = ToLower(line.substr(0, 64));
        bool isHex = true;
        for (char c : h) if (!isxdigit((unsigned char)c)) { isHex = false; break; }
        if (!isHex) continue;
        std::string rest = Trim(line.substr(64));
        if (!rest.empty() && (rest[0] == '*' || rest[0] == '.')) {
            if (rest[0] == '*') rest = Trim(rest.substr(1));
            if (rest.size() >= 2 && rest[0] == '.' && (rest[1] == '/' || rest[1] == '\\')) rest = rest.substr(2);
        }
        if (ToLower(rest) == targetFileLower) {
            hexOut = h;
            return true;
        }
    }
    return false;
}

inline bool DownloadAndVerify(const ReleaseInfo& rel, const std::wstring& destZip, std::string& errOut,
                              ProgressFn cb = nullptr, void* cbCtx = nullptr) {
    if (rel.zipUrl.empty()) {
        errOut = "Guncelleme paketi (KozmosUpdate.zip) baglantisi yok";
        return false;
    }
    if (!HttpFetch(Utf8ToWide(rel.zipUrl), nullptr, destZip, 1600uLL * 1024 * 1024, errOut, false, cb, cbCtx, 2, 70)) {
        DeleteFileW(destZip.c_str());
        return false;
    }
    if (cb) cb(72, 0, 0, "sha256", cbCtx);
    if (!rel.sumsUrl.empty()) {
        std::string sumsBody, sumErr;
        if (!HttpFetch(Utf8ToWide(rel.sumsUrl), &sumsBody, L"", 1024uLL * 1024, sumErr, false)) {
            DeleteFileW(destZip.c_str());
            errOut = "SHA256SUMS.txt indirilemedi (" + sumErr + ")";
            return false;
        }
        std::string expected;
        if (FindExpectedSha256(sumsBody, "kozmosupdate.zip", expected)) {
            std::string actual = Sha256File(destZip);
            if (actual.empty() || actual != expected) {
                DeleteFileW(destZip.c_str());
                errOut = "SHA-256 dogrulama hatasi";
                return false;
            }
        }
    }
    if (cb) cb(78, 0, 0, "verify_done", cbCtx);
    return true;
}

}  // namespace kzgh
