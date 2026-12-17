#include "audio_engine.h"

#include <audioclient.h>
#include <avrt.h>
#include <mmdeviceapi.h>
#include <mfapi.h>
#include <mferror.h>
#include <mfidl.h>
#include <mfreadwrite.h>
#include <shlobj.h>
#include <shlwapi.h>

#include <algorithm>
#include <cmath>
#include <condition_variable>
#include <cstdio>
#include <cstring>
#include <mutex>
#include <thread>

namespace kzmusic {

namespace {

const CLSID CLSID_MSOpusDecMFT = {0x63E17C10, 0x2D43, 0x4C42, {0x8F, 0xE3, 0x8D, 0x8B, 0x63, 0xE4, 0x6A, 0x6A}};
const GUID MFAudioFormat_Opus_MFT = {0x0000704F, 0x0000, 0x0010, {0x80, 0x00, 0x00, 0xAA, 0x00, 0x38, 0x9B, 0x71}};

constexpr UINT32 kOutRate = 48000;
constexpr UINT32 kOutCh = 2;
constexpr uint64_t kMaxCacheBytes = 512ULL * 1024ULL * 1024ULL;

static bool FileExistsW(const std::wstring& p) {
    DWORD a = GetFileAttributesW(p.c_str());
    return a != INVALID_FILE_ATTRIBUTES && !(a & FILE_ATTRIBUTE_DIRECTORY);
}

static void EnsureDirW(const std::wstring& p) {
    SHCreateDirectoryExW(nullptr, p.c_str(), nullptr);
}

static std::wstring FindFirstOpusRecursive(const std::wstring& dir) {
    WIN32_FIND_DATAW fd{};
    HANDLE h = FindFirstFileW((dir + L"\\*").c_str(), &fd);
    if (h == INVALID_HANDLE_VALUE) return L"";
    std::wstring found;
    do {
        if (wcscmp(fd.cFileName, L".") == 0 || wcscmp(fd.cFileName, L"..") == 0) continue;
        std::wstring full = dir + L"\\" + fd.cFileName;
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
            found = FindFirstOpusRecursive(full);
            if (!found.empty()) break;
        } else {
            const wchar_t* ext = PathFindExtensionW(fd.cFileName);
            if (ext && _wcsicmp(ext, L".opus") == 0) {
                found = full;
                break;
            }
        }
    } while (FindNextFileW(h, &fd));
    FindClose(h);
    return found;
}

static void DeleteDirRecursiveW(const std::wstring& dir) {
    WIN32_FIND_DATAW fd{};
    HANDLE h = FindFirstFileW((dir + L"\\*").c_str(), &fd);
    if (h == INVALID_HANDLE_VALUE) return;
    do {
        if (wcscmp(fd.cFileName, L".") == 0 || wcscmp(fd.cFileName, L"..") == 0) continue;
        std::wstring full = dir + L"\\" + fd.cFileName;
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
            DeleteDirRecursiveW(full);
        } else {
            DeleteFileW(full.c_str());
        }
    } while (FindNextFileW(h, &fd));
    FindClose(h);
    RemoveDirectoryW(dir.c_str());
}

static void EnforceCacheBudget(const std::wstring& cacheDir, const std::wstring& protectFile) {
    struct Entry { std::wstring path; uint64_t size; FILETIME atime; };
    std::vector<Entry> files;
    uint64_t total = 0;
    WIN32_FIND_DATAW fd{};
    HANDLE h = FindFirstFileW((cacheDir + L"\\*.opus").c_str(), &fd);
    if (h == INVALID_HANDLE_VALUE) return;
    do {
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue;
        std::wstring full = cacheDir + L"\\" + fd.cFileName;
        uint64_t sz = (uint64_t(fd.nFileSizeHigh) << 32) | fd.nFileSizeLow;
        total += sz;
        if (_wcsicmp(full.c_str(), protectFile.c_str()) != 0) {
            files.push_back({full, sz, fd.ftLastAccessTime});
        }
    } while (FindNextFileW(h, &fd));
    FindClose(h);

    if (total <= kMaxCacheBytes) return;
    std::sort(files.begin(), files.end(), [](const Entry& a, const Entry& b) {
        return CompareFileTime(&a.atime, &b.atime) < 0;
    });
    for (const auto& f : files) {
        if (total <= (kMaxCacheBytes * 4) / 5) break;
        if (DeleteFileW(f.path.c_str())) {
            total -= f.size;
        }
    }
}

struct OggPage {
    uint64_t granulePos = 0;
    uint64_t startSample = 0;
    std::vector<std::vector<uint8_t>> packets;
};

class OggOpusDecoder {
public:
    ~OggOpusDecoder() { Close(); }

    bool Open(const std::wstring& path) {
        Close();
        FILE* f = _wfsopen(path.c_str(), L"rb", _SH_DENYNO);
        if (!f) return false;
        _fseeki64(f, 0, SEEK_END);
        __int64 sz = _ftelli64(f);
        _fseeki64(f, 0, SEEK_SET);
        if (sz <= 64 || sz > 256 * 1024 * 1024) { fclose(f); return false; }
        std::vector<uint8_t> raw(static_cast<size_t>(sz));
        size_t got = fread(raw.data(), 1, raw.size(), f);
        fclose(f);
        raw.resize(got);

        size_t pos = 0;
        std::vector<uint8_t> curPkt;
        uint64_t prevGran = 0;
        while (pos + 27 <= raw.size()) {
            if (memcmp(raw.data() + pos, "OggS", 4) != 0) break;
            uint64_t gran = 0;
            memcpy(&gran, raw.data() + pos + 6, 8);
            uint8_t nseg = raw[pos + 26];
            if (pos + 27 + nseg > raw.size()) break;
            const uint8_t* segs = raw.data() + pos + 27;
            size_t dataOff = pos + 27 + nseg;
            size_t dataLen = 0;
            for (int i = 0; i < nseg; ++i) dataLen += segs[i];
            if (dataOff + dataLen > raw.size()) break;

            OggPage pg;
            pg.granulePos = gran;
            pg.startSample = prevGran;
            size_t p = dataOff;
            for (int i = 0; i < nseg; ++i) {
                curPkt.insert(curPkt.end(), raw.data() + p, raw.data() + p + segs[i]);
                p += segs[i];
                if (segs[i] < 255) {
                    if (m_head.empty() && curPkt.size() >= 19 && memcmp(curPkt.data(), "OpusHead", 8) == 0) {
                        m_head = curPkt;
                        m_channels = m_head[9] ? m_head[9] : 2;
                        uint16_t pre = 0;
                        memcpy(&pre, m_head.data() + 10, 2);
                        m_preSkip = pre;
                    } else if (curPkt.size() >= 8 && memcmp(curPkt.data(), "OpusTags", 8) == 0) {
                        // metadata header
                    } else {
                        pg.packets.push_back(std::move(curPkt));
                    }
                    curPkt.clear();
                }
            }
            if (!pg.packets.empty()) {
                if (gran != ~0ULL) {
                    m_maxGranule = gran;
                    prevGran = gran;
                }
                m_pages.push_back(std::move(pg));
            }
            pos = dataOff + dataLen;
        }
        if (m_head.empty() || m_pages.empty()) { Close(); return false; }

        if (FAILED(CoCreateInstance(CLSID_MSOpusDecMFT, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&m_mft))) || !m_mft) {
            Close();
            return false;
        }
        IMFMediaType* inT = nullptr;
        MFCreateMediaType(&inT);
        inT->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Audio);
        inT->SetGUID(MF_MT_SUBTYPE, MFAudioFormat_Opus_MFT);
        inT->SetUINT32(MF_MT_AUDIO_NUM_CHANNELS, m_channels);
        inT->SetUINT32(MF_MT_AUDIO_SAMPLES_PER_SECOND, kOutRate);
        inT->SetUINT32(MF_MT_AUDIO_CHANNEL_MASK, m_channels == 1 ? 4u : 3u);
        inT->SetBlob(MF_MT_USER_DATA, m_head.data(), static_cast<UINT32>(m_head.size()));
        HRESULT hri = m_mft->SetInputType(0, inT, 0);
        inT->Release();
        if (FAILED(hri)) { Close(); return false; }

        bool outOk = false;
        for (DWORD idx = 0; ; ++idx) {
            IMFMediaType* avOut = nullptr;
            if (FAILED(m_mft->GetOutputAvailableType(0, idx, &avOut))) break;
            GUID sub{};
            avOut->GetGUID(MF_MT_SUBTYPE, &sub);
            if (sub == MFAudioFormat_Float) {
                outOk = SUCCEEDED(m_mft->SetOutputType(0, avOut, 0));
                avOut->Release();
                break;
            }
            avOut->Release();
        }
        if (!outOk) { Close(); return false; }

        m_mft->GetOutputStreamInfo(0, &m_osi);
        m_mft->ProcessMessage(MFT_MESSAGE_NOTIFY_BEGIN_STREAMING, 0);
        m_mft->ProcessMessage(MFT_MESSAGE_NOTIFY_START_OF_STREAM, 0);

        m_pageIdx = 0;
        m_pktIdx = 0;
        m_skipFrames = m_preSkip;
        m_curFrame = 0;
        m_pcmRing.clear();
        m_ringRead = 0;
        return true;
    }

    void Close() {
        if (m_mft) { m_mft->Release(); m_mft = nullptr; }
        m_pages.clear();
        m_head.clear();
        m_pcmRing.clear();
        m_ringRead = 0;
    }

    double DurationSec() const {
        if (m_maxGranule <= m_preSkip) return 0.0;
        return double(m_maxGranule - m_preSkip) / double(kOutRate);
    }

    double PositionSec() const {
        return double(m_curFrame) / double(kOutRate);
    }

    void SeekSec(double sec) {
        if (!m_mft || m_pages.empty()) return;
        double dur = DurationSec();
        sec = std::clamp(sec, 0.0, dur > 0.2 ? dur - 0.1 : 0.0);
        uint64_t targetGran = static_cast<uint64_t>(sec * kOutRate) + m_preSkip;

        // Decode 2 preroll pages (40-80ms) before target for clean MDCT convergence
        size_t lo = 0, hi = m_pages.size();
        while (lo + 1 < hi) {
            size_t mid = lo + (hi - lo) / 2;
            if (m_pages[mid].granulePos != ~0ULL && m_pages[mid].granulePos <= targetGran) lo = mid;
            else hi = mid;
        }
        size_t startPg = (lo > 2) ? (lo - 2) : 0;
        uint64_t startGran = (startPg == 0) ? 0 : m_pages[startPg - 1].granulePos;
        if (startGran == ~0ULL) startGran = m_pages[startPg].startSample;

        m_mft->ProcessMessage(MFT_MESSAGE_COMMAND_FLUSH, 0);
        m_mft->ProcessMessage(MFT_MESSAGE_NOTIFY_START_OF_STREAM, 0);
        m_pcmRing.clear();
        m_ringRead = 0;
        m_pageIdx = startPg;
        m_pktIdx = 0;
        m_skipFrames = (targetGran > startGran) ? (targetGran - startGran) : 0;
        m_curFrame = (targetGran > m_preSkip) ? (targetGran - m_preSkip) : 0;
    }

    // Returns stereo 48kHz interleaved float frames read (0 on EOF)
    size_t ReadFrames(float* outStereo, size_t maxFrames) {
        size_t written = 0;
        while (written < maxFrames) {
            if (m_ringRead < m_pcmRing.size()) {
                size_t availFrames = (m_pcmRing.size() - m_ringRead) / kOutCh;
                if (m_skipFrames > 0) {
                    size_t sk = static_cast<size_t>((std::min<uint64_t>)(m_skipFrames, availFrames));
                    m_ringRead += sk * kOutCh;
                    m_skipFrames -= sk;
                    continue;
                }
                size_t take = (std::min)(maxFrames - written, availFrames);
                memcpy(outStereo + written * kOutCh, m_pcmRing.data() + m_ringRead, take * kOutCh * sizeof(float));
                m_ringRead += take * kOutCh;
                written += take;
                m_curFrame += take;
                continue;
            }
            if (!DecodeNextPacket()) break;
        }
        return written;
    }

private:
    bool DecodeNextPacket() {
        m_pcmRing.clear();
        m_ringRead = 0;
        while (m_pageIdx < m_pages.size()) {
            const auto& pg = m_pages[m_pageIdx];
            if (m_pktIdx >= pg.packets.size()) {
                m_pageIdx++;
                m_pktIdx = 0;
                continue;
            }
            const auto& pkt = pg.packets[m_pktIdx++];
            IMFSample* inS = nullptr;
            IMFMediaBuffer* inB = nullptr;
            if (FAILED(MFCreateSample(&inS)) || FAILED(MFCreateMemoryBuffer(static_cast<DWORD>(pkt.size()), &inB))) {
                if (inS) inS->Release();
                return false;
            }
            BYTE* dst = nullptr;
            if (SUCCEEDED(inB->Lock(&dst, nullptr, nullptr))) {
                memcpy(dst, pkt.data(), pkt.size());
                inB->Unlock();
            }
            inB->SetCurrentLength(static_cast<DWORD>(pkt.size()));
            inS->AddBuffer(inB);
            inB->Release();
            m_mft->ProcessInput(0, inS, 0);
            inS->Release();

            bool gotAny = false;
            for (;;) {
                MFT_OUTPUT_DATA_BUFFER odb{};
                IMFSample* outS = nullptr;
                if (!(m_osi.dwFlags & (MFT_OUTPUT_STREAM_PROVIDES_SAMPLES | MFT_OUTPUT_STREAM_CAN_PROVIDE_SAMPLES))) {
                    IMFMediaBuffer* outB = nullptr;
                    MFCreateSample(&outS);
                    MFCreateMemoryBuffer(m_osi.cbSize ? m_osi.cbSize : 65536, &outB);
                    outS->AddBuffer(outB);
                    outB->Release();
                    odb.pSample = outS;
                }
                DWORD status = 0;
                HRESULT hrp = m_mft->ProcessOutput(0, 1, &odb, &status);
                if (odb.pEvents) odb.pEvents->Release();
                if (hrp == MF_E_TRANSFORM_NEED_MORE_INPUT || FAILED(hrp)) {
                    if (outS) outS->Release();
                    break;
                }
                IMFSample* gotS = odb.pSample ? odb.pSample : outS;
                IMFMediaBuffer* cb = nullptr;
                if (gotS && SUCCEEDED(gotS->ConvertToContiguousBuffer(&cb)) && cb) {
                    BYTE* ptr = nullptr;
                    DWORD len = 0;
                    if (SUCCEEDED(cb->Lock(&ptr, nullptr, &len))) {
                        const float* fp = reinterpret_cast<const float*>(ptr);
                        size_t nf = len / sizeof(float);
                        if (m_channels == 1) {
                            for (size_t i = 0; i < nf; ++i) {
                                m_pcmRing.push_back(fp[i]);
                                m_pcmRing.push_back(fp[i]);
                            }
                        } else {
                            m_pcmRing.insert(m_pcmRing.end(), fp, fp + nf);
                        }
                        gotAny = true;
                        cb->Unlock();
                    }
                    cb->Release();
                }
                if (gotS) gotS->Release();
            }
            if (gotAny) return true;
        }
        return false;
    }

    IMFTransform* m_mft = nullptr;
    MFT_OUTPUT_STREAM_INFO m_osi{};
    std::vector<uint8_t> m_head;
    std::vector<OggPage> m_pages;
    uint32_t m_channels = 2;
    uint16_t m_preSkip = 0;
    uint64_t m_maxGranule = 0;
    size_t m_pageIdx = 0;
    size_t m_pktIdx = 0;
    uint64_t m_skipFrames = 0;
    uint64_t m_curFrame = 0;
    std::vector<float> m_pcmRing;
    size_t m_ringRead = 0;
};

class MfSourceDecoder {
public:
    ~MfSourceDecoder() { Close(); }

    bool Open(const std::wstring& path) {
        Close();
        if (FAILED(MFCreateSourceReaderFromURL(path.c_str(), nullptr, &m_sr)) || !m_sr) return false;
        IMFMediaType* outT = nullptr;
        MFCreateMediaType(&outT);
        outT->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Audio);
        outT->SetGUID(MF_MT_SUBTYPE, MFAudioFormat_Float);
        outT->SetUINT32(MF_MT_AUDIO_NUM_CHANNELS, kOutCh);
        outT->SetUINT32(MF_MT_AUDIO_SAMPLES_PER_SECOND, kOutRate);
        HRESULT hr = m_sr->SetCurrentMediaType(MF_SOURCE_READER_FIRST_AUDIO_STREAM, nullptr, outT);
        outT->Release();
        if (FAILED(hr)) { Close(); return false; }

        PROPVARIANT var{};
        PropVariantInit(&var);
        if (SUCCEEDED(m_sr->GetPresentationAttribute(MF_SOURCE_READER_MEDIASOURCE, MF_PD_DURATION, &var))) {
            m_durSec = double(var.uhVal.QuadPart) / 10000000.0;
        }
        PropVariantClear(&var);
        m_curSec = 0.0;
        m_ring.clear();
        m_ringRead = 0;
        return true;
    }

    void Close() {
        if (m_sr) { m_sr->Release(); m_sr = nullptr; }
        m_ring.clear();
        m_ringRead = 0;
    }

    double DurationSec() const { return m_durSec; }
    double PositionSec() const { return m_curSec; }

    void SeekSec(double sec) {
        if (!m_sr) return;
        sec = std::clamp(sec, 0.0, m_durSec > 0.2 ? m_durSec - 0.1 : 0.0);
        PROPVARIANT var{};
        PropVariantInit(&var);
        var.vt = VT_I8;
        var.hVal.QuadPart = static_cast<LONGLONG>(sec * 10000000.0);
        m_sr->SetCurrentPosition(GUID_NULL, var);
        PropVariantClear(&var);
        m_ring.clear();
        m_ringRead = 0;
        m_curSec = sec;
    }

    size_t ReadFrames(float* outStereo, size_t maxFrames) {
        size_t written = 0;
        while (written < maxFrames) {
            if (m_ringRead < m_ring.size()) {
                size_t avail = (m_ring.size() - m_ringRead) / kOutCh;
                size_t take = (std::min)(maxFrames - written, avail);
                memcpy(outStereo + written * kOutCh, m_ring.data() + m_ringRead, take * kOutCh * sizeof(float));
                m_ringRead += take * kOutCh;
                written += take;
                m_curSec += double(take) / double(kOutRate);
                continue;
            }
            m_ring.clear();
            m_ringRead = 0;
            DWORD flags = 0;
            LONGLONG ts = 0;
            IMFSample* s = nullptr;
            HRESULT hr = m_sr->ReadSample(MF_SOURCE_READER_FIRST_AUDIO_STREAM, 0, nullptr, &flags, &ts, &s);
            if (FAILED(hr) || (flags & MF_SOURCE_READERF_ENDOFSTREAM) || !s) {
                if (s) s->Release();
                break;
            }
            IMFMediaBuffer* b = nullptr;
            if (SUCCEEDED(s->ConvertToContiguousBuffer(&b)) && b) {
                BYTE* ptr = nullptr;
                DWORD cb = 0;
                if (SUCCEEDED(b->Lock(&ptr, nullptr, &cb))) {
                    const float* fp = reinterpret_cast<const float*>(ptr);
                    m_ring.insert(m_ring.end(), fp, fp + (cb / sizeof(float)));
                    b->Unlock();
                }
                b->Release();
            }
            s->Release();
        }
        return written;
    }

private:
    IMFSourceReader* m_sr = nullptr;
    double m_durSec = 0.0;
    double m_curSec = 0.0;
    std::vector<float> m_ring;
    size_t m_ringRead = 0;
};

}  // namespace

struct AudioEngine::Impl {
    AudioEngine* owner = nullptr;
    std::wstring modDir;
    std::wstring cacheDir;
    std::wstring gameDir;
    std::wstring vicerpfExe;

    std::mutex mu;
    std::condition_variable cv;
    bool stopping = false;
    bool running = false;

    uint64_t serial = 0;
    bool hasPendingPlay = false;
    AudioRequest pendingReq;
    bool hasPreload = false;
    AudioRequest preloadReq;

    std::mutex errMu;
    std::wstring lastErr;

    std::thread renderThread;
    std::thread preloadThread;

    void SetError(const std::wstring& e) {
        std::lock_guard<std::mutex> lk(errMu);
        lastErr = e;
    }

    bool ExtractAwcToCache(const AudioRequest& req, std::wstring& outPath) {
        if (!req.customPath.empty()) {
            outPath = req.customPath;
            return FileExistsW(outPath);
        }
        EnsureDirW(cacheDir);
        outPath = cacheDir + L"\\" + req.cacheKey;
        if (FileExistsW(outPath)) return true;

        if (!FileExistsW(vicerpfExe) || gameDir.empty()) {
            SetError(L"vicerpf.exe or game_dir missing");
            return false;
        }
        std::wstring tmpDir = cacheDir + L"\\_tmp_" + std::to_wstring(GetTickCount64());
        EnsureDirW(tmpDir);
        std::wstring exeArg = gameDir + L"\\game_scarlett_master.exe";
        std::wstring rpfArg = gameDir + L"\\audio.rpf/sfx/" + req.awcRpf + L"/" + req.awcName;

        std::wstring cmd = L"\"" + vicerpfExe + L"\"";
        if (FileExistsW(exeArg)) cmd += L" --exe \"" + exeArg + L"\"";
        cmd += L" convert -o \"" + tmpDir + L"\" \"" + rpfArg + L"\"";

        STARTUPINFOW si{};
        si.cb = sizeof(si);
        si.dwFlags = STARTF_USESHOWWINDOW;
        si.wShowWindow = SW_HIDE;
        PROCESS_INFORMATION pi{};
        std::vector<wchar_t> cmdBuf(cmd.begin(), cmd.end());
        cmdBuf.push_back(L'\0');
        BOOL ok = CreateProcessW(nullptr, cmdBuf.data(), nullptr, nullptr, FALSE,
                                 CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi);
        if (!ok) {
            DeleteDirRecursiveW(tmpDir);
            SetError(L"Failed to start vicerpf.exe");
            return false;
        }
        WaitForSingleObject(pi.hProcess, 15000);
        CloseHandle(pi.hProcess);
        CloseHandle(pi.hThread);

        std::wstring opus = FindFirstOpusRecursive(tmpDir);
        bool moved = false;
        if (!opus.empty()) {
            moved = MoveFileExW(opus.c_str(), outPath.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_COPY_ALLOWED) != FALSE;
        }
        DeleteDirRecursiveW(tmpDir);
        if (!moved) {
            SetError(L"Audio extract failed: " + req.awcName);
            return false;
        }
        EnforceCacheBudget(cacheDir, outPath);
        return true;
    }

    void PreloadLoop() {
        for (;;) {
            AudioRequest req;
            {
                std::unique_lock<std::mutex> lk(mu);
                cv.wait(lk, [&] { return stopping || hasPreload; });
                if (stopping) break;
                req = std::move(preloadReq);
                hasPreload = false;
            }
            std::wstring outPath;
            ExtractAwcToCache(req, outPath);
        }
    }

    // Active playback state shared with seek commands
    std::mutex seekMu;
    bool pendingSeek = false;
    double seekTargetSec = 0.0;
    bool seekRelative = false;

    void RenderLoop() {
        CoInitializeEx(nullptr, COINIT_MULTITHREADED);
        MFStartup(MF_VERSION);

        DWORD taskIdx = 0;
        HANDLE hMmcss = AvSetMmThreadCharacteristicsW(L"Pro Audio", &taskIdx);

        for (;;) {
            AudioRequest req;
            uint64_t mySerial = 0;
            {
                std::unique_lock<std::mutex> lk(mu);
                cv.wait(lk, [&] { return stopping || hasPendingPlay; });
                if (stopping) break;
                req = std::move(pendingReq);
                mySerial = serial;
                hasPendingPlay = false;
            }

            owner->m_loading.store(true);
            owner->m_finished.store(false);
            owner->m_posSec.store(0.0);
            if (req.expectedDurationSec > 0.0) owner->m_durSec.store(req.expectedDurationSec);

            std::wstring audioPath;
            if (!ExtractAwcToCache(req, audioPath)) {
                owner->m_loading.store(false);
                owner->m_active.store(false);
                continue;
            }
            {
                std::lock_guard<std::mutex> lk(mu);
                if (stopping || mySerial != serial) {
                    owner->m_loading.store(false);
                    continue;
                }
            }

            OggOpusDecoder opusDec;
            MfSourceDecoder mfDec;
            bool isOpus = req.customPath.empty();
            bool openOk = isOpus ? opusDec.Open(audioPath) : mfDec.Open(audioPath);
            if (!openOk) {
                owner->m_loading.store(false);
                owner->m_active.store(false);
                SetError(L"Failed to decode: " + audioPath);
                continue;
            }
            double dur = isOpus ? opusDec.DurationSec() : mfDec.DurationSec();
            if (dur > 0.1) owner->m_durSec.store(dur);

            IMMDeviceEnumerator* enumr = nullptr;
            IMMDevice* dev = nullptr;
            IAudioClient* ac = nullptr;
            IAudioRenderClient* rc = nullptr;
            HANDLE ev = CreateEventW(nullptr, FALSE, FALSE, nullptr);

            WAVEFORMATIEEEFLOATEX wfx{};
            wfx.Format.wFormatTag = WAVE_FORMAT_EXTENSIBLE;
            wfx.Format.nChannels = kOutCh;
            wfx.Format.nSamplesPerSec = kOutRate;
            wfx.Format.wBitsPerSample = 32;
            wfx.Format.nBlockAlign = (kOutCh * 32) / 8;
            wfx.Format.nAvgBytesPerSec = kOutRate * wfx.Format.nBlockAlign;
            wfx.Format.cbSize = sizeof(WAVEFORMATIEEEFLOATEX) - sizeof(WAVEFORMATEX);
            wfx.Samples.wValidBitsPerSample = 32;
            wfx.dwChannelMask = SPEAKER_FRONT_LEFT | SPEAKER_FRONT_RIGHT;
            wfx.SubFormat = KSDATAFORMAT_SUBTYPE_IEEE_FLOAT;

            bool audioInit = false;
            UINT32 bufFrames = 0;
            if (SUCCEEDED(CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL, IID_PPV_ARGS(&enumr))) &&
                SUCCEEDED(enumr->GetDefaultAudioEndpoint(eRender, eConsole, &dev)) &&
                SUCCEEDED(dev->Activate(__uuidof(IAudioClient), CLSCTX_ALL, nullptr, reinterpret_cast<void**>(&ac)))) {
                DWORD flags = AUDCLNT_STREAMFLAGS_EVENTCALLBACK | AUDCLNT_STREAMFLAGS_AUTOCONVERTPCM | AUDCLNT_STREAMFLAGS_SRC_DEFAULT_QUALITY;
                REFERENCE_TIME dur100ns = 400000; // 40ms low-latency buffer
                if (SUCCEEDED(ac->Initialize(AUDCLNT_SHAREMODE_SHARED, flags, dur100ns, 0, &wfx.Format, nullptr)) &&
                    SUCCEEDED(ac->GetBufferSize(&bufFrames)) &&
                    SUCCEEDED(ac->SetEventHandle(ev)) &&
                    SUCCEEDED(ac->GetService(IID_PPV_ARGS(&rc))) &&
                    SUCCEEDED(ac->Start())) {
                    audioInit = true;
                }
            }

            owner->m_loading.store(false);
            if (!audioInit) {
                owner->m_active.store(false);
                if (rc) rc->Release();
                if (ac) ac->Release();
                if (dev) dev->Release();
                if (enumr) enumr->Release();
                if (ev) CloseHandle(ev);
                continue;
            }

            {
                std::lock_guard<std::mutex> slk(seekMu);
                pendingSeek = false;
            }
            owner->m_active.store(true);

            std::vector<float> tmp(bufFrames * kOutCh);
            float curGain = 0.0f;
            bool ended = false;

            while (!stopping) {
                {
                    std::lock_guard<std::mutex> lk(mu);
                    if (stopping || mySerial != serial) break;
                }
                {
                    std::lock_guard<std::mutex> slk(seekMu);
                    if (pendingSeek) {
                        double cur = isOpus ? opusDec.PositionSec() : mfDec.PositionSec();
                        double tgt = seekRelative ? (cur + seekTargetSec) : seekTargetSec;
                        if (isOpus) opusDec.SeekSec(tgt);
                        else mfDec.SeekSec(tgt);
                        pendingSeek = false;
                        owner->m_posSec.store(isOpus ? opusDec.PositionSec() : mfDec.PositionSec());
                    }
                }

                WaitForSingleObject(ev, 50);
                UINT32 pad = 0;
                if (FAILED(ac->GetCurrentPadding(&pad))) break;
                UINT32 avail = (bufFrames > pad) ? (bufFrames - pad) : 0;
                if (avail == 0) continue;

                BYTE* dst = nullptr;
                if (FAILED(rc->GetBuffer(avail, &dst))) break;
                float* fDst = reinterpret_cast<float*>(dst);

                ULONGLONG lastTick = owner->m_lastTickMs.load(std::memory_order_relaxed);
                bool scriptStalled = (lastTick > 0) && (GetTickCount64() - lastTick >= 380);
                bool isPausedNow = owner->m_paused.load() || scriptStalled;
                float targetGain = (isPausedNow || owner->m_muted.load())
                    ? 0.0f
                    : (std::clamp(owner->m_userVol.load(), 0.0f, 1.0f) * std::clamp(owner->m_duck.load(), 0.0f, 1.0f));

                if (isPausedNow) {
                    memset(fDst, 0, avail * kOutCh * sizeof(float));
                    curGain = 0.0f;
                    owner->m_level.store(0.0f);
                } else {
                    size_t got = isOpus ? opusDec.ReadFrames(tmp.data(), avail) : mfDec.ReadFrames(tmp.data(), avail);
                    if (got < avail) {
                        memset(tmp.data() + got * kOutCh, 0, (avail - got) * kOutCh * sizeof(float));
                        ended = true;
                    }
                    double sumSq = 0.0;
                    const float step = 1.0f / float(kOutRate * 0.08f);
                    for (UINT32 i = 0; i < avail; ++i) {
                        if (curGain < targetGain) curGain = (std::min)(targetGain, curGain + step);
                        else if (curGain > targetGain) curGain = (std::max)(targetGain, curGain - step);
                        float l = tmp[i * 2] * curGain;
                        float r = tmp[i * 2 + 1] * curGain;
                        fDst[i * 2] = l;
                        fDst[i * 2 + 1] = r;
                        sumSq += double(l) * double(l) + double(r) * double(r);
                    }
                    float rms = float(sqrt(sumSq / double(avail * 2)));
                    owner->m_level.store((std::min)(1.0f, rms * 2.8f));
                    owner->m_posSec.store(isOpus ? opusDec.PositionSec() : mfDec.PositionSec());
                }

                rc->ReleaseBuffer(avail, 0);
                if (ended) {
                    Sleep(60);
                    break;
                }
            }

            ac->Stop();
            rc->Release();
            ac->Release();
            dev->Release();
            enumr->Release();
            CloseHandle(ev);

            bool sameTrack = false;
            {
                std::lock_guard<std::mutex> lk(mu);
                sameTrack = (!stopping && mySerial == serial);
            }
            if (sameTrack) {
                owner->m_active.store(false);
                owner->m_level.store(0.0f);
                if (ended) owner->m_finished.store(true);
            }
        }

        if (hMmcss) AvRevertMmThreadCharacteristics(hMmcss);
        MFShutdown();
        CoUninitialize();
    }
};

AudioEngine::AudioEngine() { m_impl = new Impl(); m_impl->owner = this; }
AudioEngine::~AudioEngine() { Shutdown(); delete m_impl; m_impl = nullptr; }

void AudioEngine::Initialize(const std::wstring& modDataDir, const std::wstring& gameDir, const std::wstring& vicerpfExe) {
    if (!m_impl || m_impl->running) return;
    m_impl->modDir = modDataDir;
    m_impl->cacheDir = modDataDir + L"\\cache";
    m_impl->gameDir = gameDir;
    m_impl->vicerpfExe = vicerpfExe;
    m_impl->stopping = false;
    m_impl->running = true;
    m_impl->renderThread = std::thread(&Impl::RenderLoop, m_impl);
    m_impl->preloadThread = std::thread(&Impl::PreloadLoop, m_impl);
}

void AudioEngine::Shutdown() {
    if (!m_impl || !m_impl->running) return;
    {
        std::lock_guard<std::mutex> lk(m_impl->mu);
        m_impl->stopping = true;
        m_impl->serial++;
    }
    m_impl->cv.notify_all();
    if (m_impl->renderThread.joinable()) m_impl->renderThread.join();
    if (m_impl->preloadThread.joinable()) m_impl->preloadThread.join();
    m_impl->running = false;
    m_active.store(false);
}

bool AudioEngine::Play(const AudioRequest& req, const AudioRequest* preloadNext) {
    if (!m_impl || !m_impl->running) return false;
    m_paused.store(false);
    m_finished.store(false);
    {
        std::lock_guard<std::mutex> lk(m_impl->mu);
        m_impl->serial++;
        m_impl->pendingReq = req;
        m_impl->hasPendingPlay = true;
        if (preloadNext) {
            m_impl->preloadReq = *preloadNext;
            m_impl->hasPreload = true;
        }
    }
    m_impl->cv.notify_all();
    return true;
}

void AudioEngine::Preload(const AudioRequest& nextReq) {
    if (!m_impl || !m_impl->running) return;
    {
        std::lock_guard<std::mutex> lk(m_impl->mu);
        m_impl->preloadReq = nextReq;
        m_impl->hasPreload = true;
    }
    m_impl->cv.notify_all();
}

void AudioEngine::Stop() {
    if (!m_impl || !m_impl->running) return;
    {
        std::lock_guard<std::mutex> lk(m_impl->mu);
        m_impl->serial++;
        m_impl->hasPendingPlay = false;
    }
    m_active.store(false);
    m_paused.store(false);
    m_level.store(0.0f);
    m_impl->cv.notify_all();
}

void AudioEngine::Pause() { if (m_active.load()) m_paused.store(true); }
void AudioEngine::Resume() { if (m_active.load()) m_paused.store(false); }
void AudioEngine::TogglePause() { if (m_active.load()) m_paused.store(!m_paused.load()); }

void AudioEngine::SeekTo(double seconds) {
    if (!m_impl) return;
    std::lock_guard<std::mutex> lk(m_impl->seekMu);
    m_impl->pendingSeek = true;
    m_impl->seekRelative = false;
    m_impl->seekTargetSec = seconds;
}

void AudioEngine::SeekDelta(double deltaSeconds) {
    if (!m_impl) return;
    std::lock_guard<std::mutex> lk(m_impl->seekMu);
    m_impl->pendingSeek = true;
    m_impl->seekRelative = true;
    m_impl->seekTargetSec = deltaSeconds;
}

void AudioEngine::SetVolume(float vol01) { m_userVol.store(std::clamp(vol01, 0.0f, 1.0f)); }
void AudioEngine::SetMuted(bool muted) { m_muted.store(muted); }
void AudioEngine::SetDucking(float duck01) { m_duck.store(std::clamp(duck01, 0.0f, 1.0f)); }

std::wstring AudioEngine::GetLastError() const {
    if (!m_impl) return L"";
    std::lock_guard<std::mutex> lk(m_impl->errMu);
    return m_impl->lastErr;
}

}  // namespace kzmusic
