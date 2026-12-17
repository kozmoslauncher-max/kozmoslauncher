#include <windows.h>
#include <mfapi.h>
#include <mfidl.h>
#include <mfreadwrite.h>
#include <mferror.h>
#include <cstdio>
#include <cstdint>
#include <vector>
#include <cmath>
#include <cstring>

// Test decoding Ogg Opus via MSOpusDecoder MFT (CLSID_CMSOpusDecMFT) AND MFSourceReader
static const CLSID CLSID_MSOpusDecMFT = {0x63E17C10, 0x2D43, 0x4C42, {0x8F, 0xE3, 0x8D, 0x8B, 0x63, 0xE4, 0x6A, 0x6A}};
static const GUID MFAudioFormat_Opus_Local = {0x0000704F, 0x0000, 0x0010, {0x80, 0x00, 0x00, 0xAA, 0x00, 0x38, 0x9B, 0x71}};

struct OggPage {
    uint64_t granule;
    std::vector<std::vector<uint8_t>> packets;
};

static bool ParseOggOpus(const wchar_t* path, std::vector<OggPage>& pages, std::vector<uint8_t>& opusHead) {
    FILE* f = _wfopen(path, L"rb");
    if (!f) return false;
    fseek(f, 0, SEEK_END);
    long sz = ftell(f);
    fseek(f, 0, SEEK_SET);
    std::vector<uint8_t> buf(sz);
    fread(buf.data(), 1, sz, f);
    fclose(f);

    size_t pos = 0;
    std::vector<uint8_t> curPkt;
    while (pos + 27 <= buf.size()) {
        if (memcmp(buf.data() + pos, "OggS", 4) != 0) break;
        uint64_t gran = 0;
        memcpy(&gran, buf.data() + pos + 6, 8);
        uint8_t nseg = buf[pos + 26];
        if (pos + 27 + nseg > buf.size()) break;
        const uint8_t* segs = buf.data() + pos + 27;
        size_t dataOff = pos + 27 + nseg;
        size_t dataLen = 0;
        for (int i = 0; i < nseg; ++i) dataLen += segs[i];
        if (dataOff + dataLen > buf.size()) break;

        OggPage pg;
        pg.granule = gran;
        size_t p = dataOff;
        for (int i = 0; i < nseg; ++i) {
            curPkt.insert(curPkt.end(), buf.data() + p, buf.data() + p + segs[i]);
            p += segs[i];
            if (segs[i] < 255) {
                if (opusHead.empty() && curPkt.size() >= 19 && memcmp(curPkt.data(), "OpusHead", 8) == 0) {
                    opusHead = curPkt;
                } else if (curPkt.size() >= 8 && memcmp(curPkt.data(), "OpusTags", 8) == 0) {
                    // skip tags
                } else {
                    pg.packets.push_back(std::move(curPkt));
                }
                curPkt.clear();
            }
        }
        if (!pg.packets.empty()) pages.push_back(std::move(pg));
        pos = dataOff + dataLen;
    }
    return !pages.empty() && !opusHead.empty();
}

int wmain(int argc, wchar_t** argv) {
    if (argc < 2) return 1;
    CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    MFStartup(MF_VERSION);

    std::vector<OggPage> pages;
    std::vector<uint8_t> head;
    if (!ParseOggOpus(argv[1], pages, head)) {
        printf("Failed to parse OggOpus\n");
        return 2;
    }
    uint64_t maxGran = 0;
    for (auto& p : pages) if (p.granule != ~0ULL) maxGran = p.granule;
    printf("Parsed %zu pages, maxGran=%llu (%.2fs), head=%zu bytes\n",
           pages.size(), (unsigned long long)maxGran, double(maxGran) / 48000.0, head.size());

    // 1. Test IMFSourceReader directly on .opus file
    IMFSourceReader* sr = nullptr;
    HRESULT hr = MFCreateSourceReaderFromURL(argv[1], nullptr, &sr);
    printf("MFCreateSourceReaderFromURL hr=0x%08lX\n", hr);
    if (SUCCEEDED(hr) && sr) {
        IMFMediaType* outType = nullptr;
        MFCreateMediaType(&outType);
        outType->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Audio);
        outType->SetGUID(MF_MT_SUBTYPE, MFAudioFormat_Float);
        outType->SetUINT32(MF_MT_AUDIO_NUM_CHANNELS, 2);
        outType->SetUINT32(MF_MT_AUDIO_SAMPLES_PER_SECOND, 48000);
        HRESULT hr2 = sr->SetCurrentMediaType(MF_SOURCE_READER_FIRST_AUDIO_STREAM, nullptr, outType);
        outType->Release();
        printf("SourceReader SetCurrentMediaType(Float) hr=0x%08lX\n", hr2);
        if (SUCCEEDED(hr2)) {
            PROPVARIANT var;
            PropVariantInit(&var);
            var.vt = VT_I8;
            var.hVal.QuadPart = 60LL * 10000000LL; // Seek to 60s
            HRESULT hrSeek = sr->SetCurrentPosition(GUID_NULL, var);
            PropVariantClear(&var);
            printf("SourceReader Seek(60s) hr=0x%08lX\n", hrSeek);
            size_t totalFloats = 0;
            double sumSq = 0.0;
            for (int f = 0; f < 50; ++f) {
                DWORD flags = 0;
                LONGLONG ts = 0;
                IMFSample* samp = nullptr;
                hr2 = sr->ReadSample(MF_SOURCE_READER_FIRST_AUDIO_STREAM, 0, nullptr, &flags, &ts, &samp);
                if (FAILED(hr2) || (flags & MF_SOURCE_READERF_ENDOFSTREAM)) break;
                if (samp) {
                    IMFMediaBuffer* buf = nullptr;
                    samp->ConvertToContiguousBuffer(&buf);
                    if (buf) {
                        BYTE* ptr = nullptr;
                        DWORD cb = 0;
                        buf->Lock(&ptr, nullptr, &cb);
                        const float* fp = reinterpret_cast<const float*>(ptr);
                        size_t n = cb / sizeof(float);
                        for (size_t i = 0; i < n; ++i) sumSq += fp[i] * fp[i];
                        totalFloats += n;
                        buf->Unlock();
                        buf->Release();
                    }
                    samp->Release();
                }
            }
            printf("SourceReader decoded %zu floats, rms=%.5f\n", totalFloats, totalFloats ? sqrt(sumSq / totalFloats) : 0.0);
        }
        sr->Release();
    }

    // 2. Test MSOpusDecMFT directly with raw Opus packets
    IMFTransform* mft = nullptr;
    hr = CoCreateInstance(CLSID_MSOpusDecMFT, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&mft));
    printf("CoCreateInstance(CMSOpusDecMFT) hr=0x%08lX\n", hr);
    if (SUCCEEDED(hr) && mft) {
        for (DWORD idx = 0; ; ++idx) {
            IMFMediaType* avIn = nullptr;
            if (FAILED(mft->GetInputAvailableType(0, idx, &avIn))) break;
            GUID sub{}; UINT32 ch = 0, sr = 0;
            avIn->GetGUID(MF_MT_SUBTYPE, &sub);
            avIn->GetUINT32(MF_MT_AUDIO_NUM_CHANNELS, &ch);
            avIn->GetUINT32(MF_MT_AUDIO_SAMPLES_PER_SECOND, &sr);
            printf("  InAvail[%lu] ch=%u sr=%u sub=%08lX\n", idx, ch, sr, sub.Data1);
            avIn->Release();
        }
        IMFMediaType* inT = nullptr;
        MFCreateMediaType(&inT);
        inT->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Audio);
        inT->SetGUID(MF_MT_SUBTYPE, MFAudioFormat_Opus_Local);
        inT->SetUINT32(MF_MT_AUDIO_NUM_CHANNELS, 2);
        inT->SetUINT32(MF_MT_AUDIO_SAMPLES_PER_SECOND, 48000);
        inT->SetUINT32(MF_MT_AUDIO_CHANNEL_MASK, 3);
        inT->SetBlob(MF_MT_USER_DATA, head.data(), (UINT32)head.size());
        HRESULT hri = mft->SetInputType(0, inT, 0);
        printf("MFT SetInputType (with USER_DATA+CHMASK) hr=0x%08lX\n", hri);
        if (FAILED(hri)) {
            inT->DeleteItem(MF_MT_USER_DATA);
            hri = mft->SetInputType(0, inT, 0);
            printf("MFT SetInputType (without USER_DATA) hr=0x%08lX\n", hri);
        }
        if (FAILED(hri)) {
            inT->DeleteItem(MF_MT_AUDIO_CHANNEL_MASK);
            hri = mft->SetInputType(0, inT, 0);
            printf("MFT SetInputType (minimal) hr=0x%08lX\n", hri);
        }
        inT->Release();

        for (DWORD idx = 0; ; ++idx) {
            IMFMediaType* avOut = nullptr;
            if (FAILED(mft->GetOutputAvailableType(0, idx, &avOut))) break;
            GUID sub{};
            UINT32 bps = 0;
            avOut->GetGUID(MF_MT_SUBTYPE, &sub);
            avOut->GetUINT32(MF_MT_AUDIO_BITS_PER_SAMPLE, &bps);
            if (sub == MFAudioFormat_Float) {
                HRESULT hro = mft->SetOutputType(0, avOut, 0);
                printf("MFT SetOutputType(Float, %u bps) hr=0x%08lX\n", bps, hro);
                avOut->Release();
                break;
            }
            avOut->Release();
        }
        mft->ProcessMessage(MFT_MESSAGE_NOTIFY_BEGIN_STREAMING, 0);
        mft->ProcessMessage(MFT_MESSAGE_NOTIFY_START_OF_STREAM, 0);
        MFT_OUTPUT_STREAM_INFO osi{};
        mft->GetOutputStreamInfo(0, &osi);
        printf("MFT OSI cbSize=%lu flags=0x%lX\n", osi.cbSize, osi.dwFlags);
        size_t totalOut = 0;
        double sumSq = 0.0;
        bool printedErr = false;
        LONGLONG pts = 0;
        for (size_t pi = 0; pi < pages.size() && pi < 40; ++pi) {
            for (const auto& pkt : pages[pi].packets) {
                IMFSample* inS = nullptr;
                IMFMediaBuffer* inB = nullptr;
                MFCreateSample(&inS);
                MFCreateMemoryBuffer((DWORD)pkt.size(), &inB);
                BYTE* p = nullptr;
                inB->Lock(&p, nullptr, nullptr);
                memcpy(p, pkt.data(), pkt.size());
                inB->Unlock();
                inB->SetCurrentLength((DWORD)pkt.size());
                inS->AddBuffer(inB);
                inS->SetSampleTime(pts);
                inS->SetSampleDuration(200000);
                pts += 200000;
                inB->Release();
                HRESULT hrIn = mft->ProcessInput(0, inS, 0);
                inS->Release();
                if (FAILED(hrIn) && !printedErr) {
                    printf("ProcessInput hr=0x%08lX (pkt len=%zu)\n", hrIn, pkt.size());
                    printedErr = true;
                }

                for (;;) {
                    MFT_OUTPUT_DATA_BUFFER odb{};
                    IMFSample* outS = nullptr;
                    if (!(osi.dwFlags & (MFT_OUTPUT_STREAM_PROVIDES_SAMPLES | MFT_OUTPUT_STREAM_CAN_PROVIDE_SAMPLES))) {
                        IMFMediaBuffer* outB = nullptr;
                        MFCreateSample(&outS);
                        MFCreateMemoryBuffer(osi.cbSize ? osi.cbSize : 65536, &outB);
                        outS->AddBuffer(outB);
                        outB->Release();
                        odb.pSample = outS;
                    }
                    DWORD status = 0;
                    HRESULT hrp = mft->ProcessOutput(0, 1, &odb, &status);
                    if (odb.pEvents) odb.pEvents->Release();
                    if (hrp == MF_E_TRANSFORM_NEED_MORE_INPUT) {
                        if (outS) outS->Release();
                        break;
                    }
                    if (FAILED(hrp)) {
                        printf("ProcessOutput hr=0x%08lX status=0x%lX\n", hrp, status);
                        if (outS) outS->Release();
                        break;
                    }
                    IMFSample* gotS = odb.pSample ? odb.pSample : outS;
                    IMFMediaBuffer* cb = nullptr;
                    if (gotS) gotS->ConvertToContiguousBuffer(&cb);
                    if (cb) {
                        BYTE* ptr = nullptr;
                        DWORD len = 0;
                        cb->Lock(&ptr, nullptr, &len);
                        const float* fp = reinterpret_cast<const float*>(ptr);
                        size_t nf = len / sizeof(float);
                        for (size_t i = 0; i < nf; ++i) sumSq += fp[i] * fp[i];
                        totalOut += nf;
                        cb->Unlock();
                        cb->Release();
                    }
                    if (gotS) gotS->Release();
                }
            }
        }
        printf("MFT decoded %zu floats, rms=%.5f\n", totalOut, totalOut ? sqrt(sumSq / totalOut) : 0.0);
        mft->Release();
    }

    MFShutdown();
    CoUninitialize();
    return 0;
}
