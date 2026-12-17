// Linux uzerinde KozmosSaves.h mantigini sinamak icin kucuk Win32 taklidi (yalnizca test)
#pragma once
#include <cstdint>
#include <cstring>
#include <cwchar>
#include <cwctype>
#include <string>
#include <vector>
#include <map>
#include <dirent.h>
#include <sys/stat.h>
#include <unistd.h>
#include <fcntl.h>
#include <cstdio>
#include <ctime>
typedef uint32_t DWORD; typedef int BOOL; typedef uint64_t ULONGLONG; typedef void* HANDLE; typedef void* HWND; typedef wchar_t* PWSTR;
typedef long HRESULT;
#define TRUE 1
#define FALSE 0
#define INVALID_FILE_ATTRIBUTES ((DWORD)-1)
#define FILE_ATTRIBUTE_DIRECTORY 0x10
#define FILE_ATTRIBUTE_REPARSE_POINT 0x400
#define FILE_ATTRIBUTE_NORMAL 0x80
#define INVALID_HANDLE_VALUE ((HANDLE)(intptr_t)-1)
#define GENERIC_READ 1
#define GENERIC_WRITE 2
#define FILE_SHARE_READ 1
#define FILE_SHARE_WRITE 2
#define FILE_SHARE_DELETE 4
#define OPEN_EXISTING 3
#define CREATE_ALWAYS 2
#define FILE_FLAG_SEQUENTIAL_SCAN 0
#define FIND_FIRST_EX_LARGE_FETCH 2
#define DRIVE_FIXED 3
#define SUCCEEDED(x) ((x) >= 0)
#define FAILED(x) ((x) < 0)
enum FINDEX_INFO_LEVELS { FindExInfoBasic };
enum FINDEX_SEARCH_OPS { FindExSearchNameMatch, FindExSearchLimitToDirectories };
struct FILETIME { DWORD dwLowDateTime, dwHighDateTime; };
struct SYSTEMTIME { unsigned short wYear, wMonth, wDayOfWeek, wDay, wHour, wMinute, wSecond, wMilliseconds; };
struct WIN32_FIND_DATAW { DWORD dwFileAttributes; FILETIME ftLastWriteTime; DWORD nFileSizeHigh, nFileSizeLow; wchar_t cFileName[260]; };
inline std::string U(const std::wstring& w) { std::string o; for (wchar_t c : w) { if (c == L'\\') o += '/'; else if (c < 0x80) o += (char)c; else { char b[8]; int n = wctomb(b, c); if (n > 0) o.append(b, n); else o += '?'; } } return o; }
inline std::wstring Wd(const char* s) { std::wstring w; mbstate_t st{}; size_t n = strlen(s); const char* p = s; while (*p) { wchar_t c; size_t r = mbrtowc(&c, p, n - (p - s), &st); if (r == 0 || r == (size_t)-1 || r == (size_t)-2) { c = (unsigned char)*p; r = 1; } w += c; p += r; } return w; }
inline DWORD GetFileAttributesW(const wchar_t* p) { struct stat st; if (lstat(U(p).c_str(), &st)) return INVALID_FILE_ATTRIBUTES; DWORD a = S_ISDIR(st.st_mode) ? FILE_ATTRIBUTE_DIRECTORY : FILE_ATTRIBUTE_NORMAL; if (S_ISLNK(st.st_mode)) a |= FILE_ATTRIBUTE_REPARSE_POINT | (stat(U(p).c_str(), &st) == 0 && S_ISDIR(st.st_mode) ? FILE_ATTRIBUTE_DIRECTORY : 0); return a; }
inline DWORD CharLowerBuffW(wchar_t* s, DWORD n) { for (DWORD i = 0; i < n; i++) s[i] = towlower(s[i]); return n; }
inline BOOL CreateDirectoryW(const wchar_t* p, void*) { return mkdir(U(p).c_str(), 0755) == 0; }
struct FindH { std::vector<WIN32_FIND_DATAW> items; size_t i = 0; };
inline HANDLE FindFirstFileExW(const wchar_t* pat, FINDEX_INFO_LEVELS, WIN32_FIND_DATAW* fd, FINDEX_SEARCH_OPS, void*, DWORD) {
    std::wstring w = pat; if (w.size() >= 2 && w.substr(w.size() - 2) == L"\\*") w.resize(w.size() - 2);
    std::string d = U(w); DIR* dir = opendir(d.c_str()); if (!dir) return INVALID_HANDLE_VALUE;
    FindH* h = new FindH; struct dirent* e;
    while ((e = readdir(dir))) { WIN32_FIND_DATAW f{}; std::wstring nm = Wd(e->d_name); wcsncpy(f.cFileName, nm.c_str(), 259); std::wstring full = w + L"\\" + nm; f.dwFileAttributes = GetFileAttributesW(full.c_str()); struct stat st; if (lstat((d + "/" + e->d_name).c_str(), &st) == 0) { uint64_t t = (uint64_t)st.st_mtime * 10000000ull + 116444736000000000ull; f.ftLastWriteTime.dwLowDateTime = (DWORD)t; f.ftLastWriteTime.dwHighDateTime = (DWORD)(t >> 32); f.nFileSizeLow = (DWORD)st.st_size; f.nFileSizeHigh = (DWORD)((uint64_t)st.st_size >> 32); } h->items.push_back(f); }
    closedir(dir); if (h->items.empty()) { delete h; return INVALID_HANDLE_VALUE; } *fd = h->items[0]; h->i = 1; return h; }
inline HANDLE FindFirstFileW(const wchar_t* p, WIN32_FIND_DATAW* fd) { return FindFirstFileExW(p, FindExInfoBasic, fd, FindExSearchNameMatch, nullptr, 0); }
inline BOOL FindNextFileW(HANDLE h, WIN32_FIND_DATAW* fd) { FindH* x = (FindH*)h; if (x->i >= x->items.size()) return FALSE; *fd = x->items[x->i++]; return TRUE; }
inline BOOL FindClose(HANDLE h) { delete (FindH*)h; return TRUE; }
inline HANDLE CreateFileW(const wchar_t* p, DWORD acc, DWORD, void*, DWORD disp, DWORD, void*) { int fd = (acc & GENERIC_WRITE) ? open(U(p).c_str(), O_WRONLY | O_CREAT | O_TRUNC, 0644) : open(U(p).c_str(), O_RDONLY); if (fd < 0) return INVALID_HANDLE_VALUE; (void)disp; return (HANDLE)(intptr_t)(fd + 1); }
inline BOOL ReadFile(HANDLE h, void* b, DWORD n, DWORD* r, void*) { ssize_t k = read((int)(intptr_t)h - 1, b, n); if (k < 0) return FALSE; *r = (DWORD)k; return TRUE; }
inline BOOL WriteFile(HANDLE h, const void* b, DWORD n, DWORD* w, void*) { ssize_t k = write((int)(intptr_t)h - 1, b, n); if (k < 0) return FALSE; *w = (DWORD)k; return TRUE; }
inline BOOL CloseHandle(HANDLE h) { close((int)(intptr_t)h - 1); return TRUE; }
extern int g_failCopyAfter;  // test: n kopyadan sonra hata
inline BOOL CopyFileW(const wchar_t* a, const wchar_t* b, BOOL) { if (g_failCopyAfter == 0) return FALSE; if (g_failCopyAfter > 0) g_failCopyAfter--; FILE* x = fopen(U(a).c_str(), "rb"); if (!x) return FALSE; FILE* y = fopen(U(b).c_str(), "wb"); if (!y) { fclose(x); return FALSE; } char buf[65536]; size_t n; while ((n = fread(buf, 1, sizeof buf, x))) fwrite(buf, 1, n, y); fclose(x); fclose(y); struct stat st; if (!stat(U(a).c_str(), &st)) { struct timespec ts[2] = {st.st_atim, st.st_mtim}; utimensat(AT_FDCWD, U(b).c_str(), ts, 0); } return TRUE; }
inline BOOL MoveFileExW(const wchar_t* a, const wchar_t* b, DWORD) { if (GetFileAttributesW(b) != INVALID_FILE_ATTRIBUTES) return FALSE; return rename(U(a).c_str(), U(b).c_str()) == 0; }
inline BOOL DeleteFileW(const wchar_t* p) { return unlink(U(p).c_str()) == 0; }
inline BOOL RemoveDirectoryW(const wchar_t* p) { return rmdir(U(p).c_str()) == 0; }
inline BOOL SetFileAttributesW(const wchar_t*, DWORD) { return TRUE; }
struct GUIDX { int id; }; typedef const GUIDX& REFKNOWNFOLDERID;
static const GUIDX FOLDERID_LocalAppData{1}, FOLDERID_RoamingAppData{2}, FOLDERID_Desktop{3}, FOLDERID_Downloads{4}, FOLDERID_Documents{5}, FOLDERID_Profile{6};
extern std::map<int, std::wstring> g_known;
inline HRESULT SHGetKnownFolderPath(REFKNOWNFOLDERID id, DWORD, void*, PWSTR* out) { auto it = g_known.find(id.id); if (it == g_known.end()) return -1; *out = wcsdup(it->second.c_str()); return 0; }
inline void CoTaskMemFree(void* p) { free(p); }
inline DWORD GetLogicalDrives() { return 0; }
inline unsigned GetDriveTypeW(const wchar_t*) { return 0; }
inline void GetLocalTime(SYSTEMTIME* st) { time_t t = time(nullptr); struct tm m; localtime_r(&t, &m); static int c = 0; *st = {(unsigned short)(m.tm_year + 1900), (unsigned short)(m.tm_mon + 1), 0, (unsigned short)m.tm_mday, (unsigned short)m.tm_hour, (unsigned short)m.tm_min, (unsigned short)((m.tm_sec + c++) % 60), 0}; }
inline BOOL FileTimeToLocalFileTime(const FILETIME* a, FILETIME* b) { *b = *a; return TRUE; }
inline BOOL FileTimeToSystemTime(const FILETIME* f, SYSTEMTIME* st) { uint64_t t = ((uint64_t)f->dwHighDateTime << 32) | f->dwLowDateTime; time_t u = (time_t)((t - 116444736000000000ull) / 10000000ull); struct tm m; gmtime_r(&u, &m); *st = {(unsigned short)(m.tm_year + 1900), (unsigned short)(m.tm_mon + 1), 0, (unsigned short)m.tm_mday, (unsigned short)m.tm_hour, (unsigned short)m.tm_min, (unsigned short)m.tm_sec, 0}; return TRUE; }
