#pragma once
#include <windows.h>
#include <mmsystem.h>
#include <gdiplus.h>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <unordered_map>
#include <vector>

namespace kzfx {

static inline float Clamp01(float x) { return x < 0.0f ? 0.0f : (x > 1.0f ? 1.0f : x); }
static inline float Lerp(float a, float b, float t) { return a + (b - a) * t; }
static inline float EaseOutCubic(float x) {
    float t = 1.0f - Clamp01(x);
    return 1.0f - t * t * t;
}
static inline float SmoothStep(float e0, float e1, float x) {
    float t = Clamp01((x - e0) / (e1 - e0));
    return t * t * (3.0f - 2.0f * t);
}
static inline float EaseInOutCubic(float x) {
    float t = Clamp01(x);
    return t < 0.5f ? 4.0f * t * t * t : 1.0f - std::pow(-2.0f * t + 2.0f, 3.0f) * 0.5f;
}
static inline float EaseOutQuint(float x) {
    float t = 1.0f - Clamp01(x);
    return 1.0f - t * t * t * t * t;
}
static inline float EaseOutBack(float x, float c1 = 1.55f) {
    float t = Clamp01(x) - 1.0f;
    float c3 = c1 + 1.0f;
    return 1.0f + c3 * t * t * t + c1 * t * t;
}

// ------------------------------------------------------------------ stereo 44.1 kHz soft velvet PlayStation-style audio
static bool g_audioEnabled = true;
static bool g_audioReady = false;
static ULONGLONG g_lastHoverSfxTick = 0;
static std::vector<BYTE> g_wavHover;
static std::vector<BYTE> g_wavClick;
static std::vector<BYTE> g_wavConfirm;
static std::vector<BYTE> g_wavIntro;

template <typename GenFn>
static void BuildStereoWav(std::vector<BYTE>& out, int durMs, float reverbMix, float lpStartHz, float lpEndHz, GenFn gen) {
    constexpr int rate = 44100;
    constexpr int ch = 2;
    const int n = std::max(128, (rate * durMs) / 1000);
    std::vector<float> dryL(n, 0.0f), dryR(n, 0.0f);

    const float durSec = static_cast<float>(n) / static_cast<float>(rate);
    for (int i = 0; i < n; ++i) {
        float t = static_cast<float>(i) / static_cast<float>(rate);
        float l = 0.0f, r = 0.0f;
        gen(t, durSec, l, r);
        dryL[i] = l;
        dryR[i] = r;
    }

    // 3-pole warm lowpass filter (removes all bright/sharp transients cleanly)
    float lp1L = 0.0f, lp2L = 0.0f, lp3L = 0.0f;
    float lp1R = 0.0f, lp2R = 0.0f, lp3R = 0.0f;
    for (int i = 0; i < n; ++i) {
        float u = static_cast<float>(i) / static_cast<float>(n);
        float cut = Lerp(lpStartHz, lpEndHz, u);
        float f = std::min(0.40f, 2.0f * std::sin(3.14159265f * cut / static_cast<float>(rate)));
        lp1L += f * (dryL[i] - lp1L);
        lp2L += f * (lp1L - lp2L);
        lp3L += f * (lp2L - lp3L);
        dryL[i] = lp3L;
        lp1R += f * (dryR[i] - lp1R);
        lp2R += f * (lp1R - lp2R);
        lp3R += f * (lp2R - lp3R);
        dryR[i] = lp3R;
    }

    // Subtle soft stereo room reverb
    std::vector<float> outL(n, 0.0f), outR(n, 0.0f);
    const int tapsL[3] = {static_cast<int>(0.018f * rate), static_cast<int>(0.036f * rate), static_cast<int>(0.061f * rate)};
    const int tapsR[3] = {static_cast<int>(0.023f * rate), static_cast<int>(0.043f * rate), static_cast<int>(0.071f * rate)};
    const float gTap[3] = {0.38f, 0.24f, 0.14f};

    float revLpL = 0.0f, revLpR = 0.0f;
    for (int i = 0; i < n; ++i) {
        float rl = 0.0f, rr = 0.0f;
        for (int k = 0; k < 3; ++k) {
            if (i >= tapsL[k]) rl += dryL[i - tapsL[k]] * gTap[k] + outR[i - tapsL[k]] * (0.12f * gTap[k]);
            if (i >= tapsR[k]) rr += dryR[i - tapsR[k]] * gTap[k] + outL[i - tapsR[k]] * (0.12f * gTap[k]);
        }
        revLpL += 0.16f * (rl - revLpL);
        revLpR += 0.16f * (rr - revLpR);

        float tail = 1.0f;
        int tailN = std::min(n / 3, static_cast<int>(0.045f * rate));
        if (i > n - tailN) tail = static_cast<float>(n - i) / static_cast<float>(std::max(1, tailN));

        outL[i] = (dryL[i] + revLpL * reverbMix) * tail;
        outR[i] = (dryR[i] + revLpR * reverbMix) * tail;
    }

    const uint32_t dataBytes = static_cast<uint32_t>(n * ch * 2);
    out.resize(44 + dataBytes);
    auto w32 = [&](size_t off, uint32_t v) { std::memcpy(&out[off], &v, 4); };
    auto w16 = [&](size_t off, uint16_t v) { std::memcpy(&out[off], &v, 2); };
    std::memcpy(&out[0], "RIFF", 4);
    w32(4, 36 + dataBytes);
    std::memcpy(&out[8], "WAVEfmt ", 8);
    w32(16, 16);
    w16(20, 1);
    w16(22, ch);
    w32(24, rate);
    w32(28, rate * ch * 2);
    w16(32, ch * 2);
    w16(34, 16);
    std::memcpy(&out[36], "data", 4);
    w32(40, dataBytes);

    int16_t* pcm = reinterpret_cast<int16_t*>(&out[44]);
    for (int i = 0; i < n; ++i) {
        float l = std::tanh(outL[i]);
        float r = std::tanh(outR[i]);
        pcm[i * 2 + 0] = static_cast<int16_t>(std::max(-0.95f, std::min(0.95f, l)) * 32767.0f);
        pcm[i * 2 + 1] = static_cast<int16_t>(std::max(-0.95f, std::min(0.95f, r)) * 32767.0f);
    }
}

static void InitAudio() {
    if (g_audioReady) return;
    g_audioReady = true;
    const float k2Pi = 6.2831853f;

    // Hover: whisper-soft muted felt touch (zero click/beep)
    BuildStereoWav(g_wavHover, 64, 0.25f, 420.0f, 260.0f, [&](float t, float /*dur*/, float& l, float& r) {
        float env = SmoothStep(0.0f, 0.008f, t) * std::exp(-t * 95.0f);
        float tone = std::sin(k2Pi * (155.0f - 30.0f * Clamp01(t / 0.025f)) * t);
        float s = 0.060f * env * tone;
        l = s * 0.96f;
        r = s * 1.04f;
    });

    // Click: soft warm muted water-drop / cushion press
    BuildStereoWav(g_wavClick, 165, 0.40f, 620.0f, 340.0f, [&](float t, float /*dur*/, float& l, float& r) {
        float att = SmoothStep(0.0f, 0.009f, t);
        float f1 = std::sin(k2Pi * 220.0f * t) * std::exp(-t * 22.0f);
        float f2 = std::sin(k2Pi * 330.0f * t) * std::exp(-t * 38.0f) * 0.14f;
        float s = 0.105f * att * (f1 + f2);
        l = s * 0.95f;
        r = s * 1.05f;
    });

    // Confirm: velvety muted major bloom (G3 - B3 - D4)
    BuildStereoWav(g_wavConfirm, 480, 0.48f, 720.0f, 380.0f, [&](float t, float /*dur*/, float& l, float& r) {
        struct Note { float hz, delay, pan, amp; };
        const Note notes[3] = {
            {196.00f, 0.000f, 0.42f, 0.40f},
            {246.94f, 0.042f, 0.56f, 0.34f},
            {293.66f, 0.084f, 0.48f, 0.32f},
        };
        float sl = 0.0f, sr = 0.0f;
        for (const Note& n : notes) {
            if (t < n.delay) continue;
            float nt = t - n.delay;
            float env = SmoothStep(0.0f, 0.022f, nt) * std::exp(-nt * 5.8f);
            float tone = std::sin(k2Pi * n.hz * nt) + 0.10f * std::sin(k2Pi * n.hz * 2.0f * nt) * std::exp(-nt * 10.0f);
            float v = n.amp * env * tone;
            sl += v * (1.0f - n.pan * 0.30f);
            sr += v * (0.70f + n.pan * 0.30f);
        }
        l = 0.115f * sl;
        r = 0.115f * sr;
    });

    // Intro: gentle warm ambient pad + soft lock-in harmonic chime synced to 2.4s K+Star reveal
    BuildStereoWav(g_wavIntro, 2200, 0.52f, 660.0f, 320.0f, [&](float t, float dur, float& l, float& r) {
        float u = Clamp01(t / dur);
        float swell = SmoothStep(0.0f, 0.14f, u) * (1.0f - SmoothStep(0.68f, 1.0f, u));
        float sub = (std::sin(k2Pi * 98.0f * t) * 0.42f + std::sin(k2Pi * 196.0f * t) * 0.30f) * swell;
        float padL = std::sin(k2Pi * 246.5f * t) * 0.22f + std::sin(k2Pi * 293.3f * t) * 0.18f;
        float padR = std::sin(k2Pi * 247.3f * t) * 0.22f + std::sin(k2Pi * 294.1f * t) * 0.18f;
        float cl = 0.0f, cr = 0.0f;
        struct Note { float hz, delay, pan, amp; };
        const Note lockNotes[3] = {
            {196.00f, 1.450f, 0.42f, 0.34f},
            {246.94f, 1.490f, 0.56f, 0.30f},
            {293.66f, 1.530f, 0.48f, 0.28f},
        };
        for (const Note& n : lockNotes) {
            if (t < n.delay) continue;
            float nt = t - n.delay;
            float env = SmoothStep(0.0f, 0.022f, nt) * std::exp(-nt * 4.8f);
            float tone = std::sin(k2Pi * n.hz * nt) + 0.08f * std::sin(k2Pi * n.hz * 2.0f * nt) * std::exp(-nt * 8.0f);
            float v = n.amp * env * tone;
            cl += v * (1.0f - n.pan * 0.28f);
            cr += v * (0.72f + n.pan * 0.28f);
        }
        l = 0.105f * (sub + swell * padL + cl);
        r = 0.105f * (sub + swell * padR + cr);
    });
}

static inline void PlayWav(const std::vector<BYTE>& wav) {
    if (!g_audioEnabled || wav.empty()) return;
    PlaySoundW(reinterpret_cast<LPCWSTR>(wav.data()), nullptr, SND_MEMORY | SND_ASYNC | SND_NODEFAULT);
}
static inline void SfxHover() {
    if (!g_audioEnabled) return;
    ULONGLONG now = GetTickCount64();
    if (now - g_lastHoverSfxTick < 68) return;
    g_lastHoverSfxTick = now;
    PlayWav(g_wavHover);
}
static inline void SfxClick() { PlayWav(g_wavClick); }
static inline void SfxConfirm() { PlayWav(g_wavConfirm); }
static inline void SfxIntro() { PlayWav(g_wavIntro); }

// ------------------------------------------------------------------ 60 FPS hover/focus state
struct AnimState {
    std::unordered_map<int, float> hover;

    float GetHover(int id) const {
        if (id == 0) return 0.0f;
        auto it = hover.find(id);
        return (it == hover.end()) ? 0.0f : it->second;
    }

    bool StepHover(int activeId, float dt = 0.016f) {
        if (activeId != 0 && hover.find(activeId) == hover.end()) hover[activeId] = 0.01f;
        bool moving = false;
        const float rise = 1.0f - std::exp(-14.0f * dt);
        const float fall = 1.0f - std::exp(-9.0f * dt);
        for (auto it = hover.begin(); it != hover.end();) {
            float target = (it->first == activeId) ? 1.0f : 0.0f;
            float diff = target - it->second;
            if (std::fabs(diff) < 0.004f) {
                if (target <= 0.0f) { it = hover.erase(it); continue; }
                it->second = 1.0f;
                ++it;
            } else {
                it->second += diff * (target > it->second ? rise : fall);
                moving = true;
                ++it;
            }
        }
        return moving;
    }
};

// ------------------------------------------------------------------ vector Discord icon & minimal emblem splash
static inline void DrawDiscordIcon(Gdiplus::Graphics& g, Gdiplus::REAL cx, Gdiplus::REAL cy, Gdiplus::REAL sz,
                                    const Gdiplus::Color& bodyCol, const Gdiplus::Color& eyeCol) {
    using namespace Gdiplus;
    REAL w = sz * 1.24f, h = sz * 0.92f;
    REAL x = cx - w * 0.5f, y = cy - h * 0.5f;
    GraphicsPath gp;
    gp.StartFigure();
    gp.AddBezier(
        PointF(x + w * 0.24f, y + h * 0.08f),
        PointF(x + w * 0.50f, y + h * 0.02f),
        PointF(x + w * 0.50f, y + h * 0.02f),
        PointF(x + w * 0.76f, y + h * 0.08f));
    gp.AddBezier(
        PointF(x + w * 0.76f, y + h * 0.08f),
        PointF(x + w * 0.96f, y + h * 0.28f),
        PointF(x + w * 1.02f, y + h * 0.68f),
        PointF(x + w * 0.84f, y + h * 0.90f));
    gp.AddLine(PointF(x + w * 0.84f, y + h * 0.90f), PointF(x + w * 0.68f, y + h * 0.80f));
    gp.AddBezier(
        PointF(x + w * 0.68f, y + h * 0.80f),
        PointF(x + w * 0.55f, y + h * 0.86f),
        PointF(x + w * 0.45f, y + h * 0.86f),
        PointF(x + w * 0.32f, y + h * 0.80f));
    gp.AddLine(PointF(x + w * 0.32f, y + h * 0.80f), PointF(x + w * 0.16f, y + h * 0.90f));
    gp.AddBezier(
        PointF(x + w * 0.16f, y + h * 0.90f),
        PointF(x - w * 0.02f, y + h * 0.68f),
        PointF(x + w * 0.04f, y + h * 0.28f),
        PointF(x + w * 0.24f, y + h * 0.08f));
    gp.CloseFigure();

    SolidBrush bb(bodyCol);
    g.FillPath(&bb, &gp);

    SolidBrush eb(eyeCol);
    REAL er = sz * 0.125f;
    g.FillEllipse(&eb, cx - w * 0.19f - er, cy - er * 0.8f, er * 2.0f, er * 2.15f);
    g.FillEllipse(&eb, cx + w * 0.19f - er, cy - er * 0.8f, er * 2.0f, er * 2.15f);
}

static inline void DrawStarRay(Gdiplus::Graphics& g, Gdiplus::REAL cx, Gdiplus::REAL cy,
                               Gdiplus::REAL outerR, Gdiplus::REAL innerR, float angleRad,
                               const Gdiplus::Color& colL, const Gdiplus::Color& colR) {
    using namespace Gdiplus;
    constexpr float kHalf = 0.6283185f;  // 36 deg
    PointF center(cx, cy);
    PointF tip(cx + std::cos(angleRad) * outerR, cy + std::sin(angleRad) * outerR);
    PointF valL(cx + std::cos(angleRad - kHalf) * innerR, cy + std::sin(angleRad - kHalf) * innerR);
    PointF valR(cx + std::cos(angleRad + kHalf) * innerR, cy + std::sin(angleRad + kHalf) * innerR);
    PointF leftTri[3] = {center, valL, tip};
    PointF rightTri[3] = {center, tip, valR};
    SolidBrush bl(colL), br(colR);
    g.FillPolygon(&bl, leftTri, 3);
    g.FillPolygon(&br, rightTri, 3);
}

static inline void DrawTwoToneStar(Gdiplus::Graphics& g, Gdiplus::REAL cx, Gdiplus::REAL cy,
                                   Gdiplus::REAL outerR, float rotRad,
                                   const Gdiplus::Color& colL, const Gdiplus::Color& colR) {
    constexpr float kTop = -1.5707963f;
    constexpr float kStep = 1.2566371f;  // 72 deg
    Gdiplus::REAL innerR = outerR * 0.39f;
    for (int k = 0; k < 5; ++k) {
        DrawStarRay(g, cx, cy, outerR, innerR, rotRad + kTop + k * kStep, colL, colR);
    }
}

template <typename EvalFn>
static inline void DrawTrimCurve(Gdiplus::Graphics& g, EvalFn evalPt, float u0, float u1, const Gdiplus::Pen& pen) {
    if (u1 - u0 <= 0.004f) return;
    constexpr int N = 28;
    Gdiplus::PointF pts[N];
    for (int i = 0; i < N; ++i) {
        float u = u0 + (u1 - u0) * (static_cast<float>(i) / static_cast<float>(N - 1));
        pts[i] = evalPt(u);
    }
    g.DrawLines(&pen, pts, N);
}

static inline void DrawVectorK(Gdiplus::Graphics& g, Gdiplus::REAL x0, Gdiplus::REAL y0,
                               Gdiplus::REAL w, Gdiplus::REAL h, const Gdiplus::Color& col) {
    using namespace Gdiplus;
    SolidBrush br(col);
    PointF stem[4] = {
        {x0, y0},
        {x0 + 0.29f * w, y0},
        {x0 + 0.29f * w, y0 + h},
        {x0, y0 + h}
    };
    PointF arm[4] = {
        {x0 + 0.27f * w, y0 + 0.44f * h},
        {x0 + 0.64f * w, y0},
        {x0 + 0.98f * w, y0},
        {x0 + 0.49f * w, y0 + 0.53f * h}
    };
    PointF leg[4] = {
        {x0 + 0.43f * w, y0 + 0.46f * h},
        {x0 + 0.63f * w, y0 + 0.41f * h},
        {x0 + 1.00f * w, y0 + h},
        {x0 + 0.67f * w, y0 + h}
    };
    g.FillPolygon(&br, stem, 4);
    g.FillPolygon(&br, arm, 4);
    g.FillPolygon(&br, leg, 4);
}

static inline void DrawIntroSplash(Gdiplus::Graphics& g, Gdiplus::Image* /*emblem*/,
                                   Gdiplus::REAL sw, Gdiplus::REAL sh, Gdiplus::REAL s,
                                   float t, const wchar_t* skipHint = L"Atlamak i\x00E7in t\x0131kla") {
    using namespace Gdiplus;
    g.SetSmoothingMode(SmoothingModeAntiAlias);
    g.SetTextRenderingHint(TextRenderingHintAntiAliasGridFit);

    t = Clamp01(t);
    float fadeOut = 1.0f - SmoothStep(0.90f, 1.0f, t);
    if (fadeOut <= 0.005f) return;

    auto mkCol = [&](float alpha01, int r, int gr, int b) {
        BYTE a = static_cast<BYTE>(std::max(0, std::min(255, static_cast<int>(255.0f * Clamp01(alpha01)))));
        return Color(a, static_cast<BYTE>(r), static_cast<BYTE>(gr), static_cast<BYTE>(b));
    };

    SolidBrush bg(mkCol(fadeOut, 0, 0, 0));
    g.FillRectangle(&bg, 0.0f, 0.0f, sw, sh);

    const REAL cx = sw * 0.5f;
    const REAL cy = sh * 0.44f;
    const REAL baseR = std::min(58.0f * s, sw * 0.055f);
    constexpr float kTop = -1.5707963f;
    constexpr float kStep = 1.2566371f;

    // 1. 5-shard spiral convergence into centered two-tone star (t = 0.00 .. 0.44)
    if (t < 0.44f) {
        float p = EaseInOutCubic(Clamp01(t / 0.25f));
        float orbitDist = Lerp(112.0f * s, 0.0f, p);
        float spin = Lerp(-2.55f, 0.0f, p);
        float settle = (t >= 0.25f && t < 0.32f) ? (1.0f + 0.07f * std::sin(3.1415926f * (t - 0.25f) / 0.07f)) : 1.0f;
        float rayScale = Lerp(0.22f, 1.0f, EaseOutCubic(Clamp01(t / 0.20f))) * settle;
        float rayAlpha = Clamp01(t / 0.08f) * fadeOut;
        if (t > 0.40f) rayAlpha *= (1.0f - SmoothStep(0.40f, 0.44f, t));

        Color cL = mkCol(rayAlpha, 255, 46, 136);
        Color cR = mkCol(rayAlpha, 255, 162, 76);
        REAL oR = baseR * rayScale;
        REAL iR = oR * 0.39f;
        for (int k = 0; k < 5; ++k) {
            float a = spin + kTop + k * kStep;
            DrawStarRay(g, cx + std::cos(a) * orbitDist, cy + std::sin(a) * orbitDist, oR, iR, a, cL, cR);
        }
    }

    // 2. Crisp circular trim-path ring draw-on & trim-off around star (t = 0.22 .. 0.52)
    if (t >= 0.22f && t <= 0.52f) {
        float ringIn = EaseInOutCubic(Clamp01((t - 0.22f) / 0.16f));
        float ringOut = EaseInOutCubic(Clamp01((t - 0.42f) / 0.10f));
        float sweep = (ringIn - ringOut) * 360.0f;
        if (sweep > 0.5f) {
            REAL ringR = baseR * 1.26f;
            Pen ringPen(mkCol(0.88f * fadeOut, 232, 230, 244), std::max(1.4f, 1.8f * s));
            ringPen.SetStartCap(LineCapRound);
            ringPen.SetEndCap(LineCapRound);
            g.DrawArc(&ringPen, cx - ringR, cy - ringR, ringR * 2.0f, ringR * 2.0f, -90.0f + 360.0f * ringOut, sweep);
        }
    }

    // Target geometry for final K + Star lockup + KOZMOS wordmark
    const REAL kH = baseR * 1.82f;
    const REAL kW = kH * 0.78f;
    const REAL finalStarR = kH * 0.26f;
    const REAL lockW = kW + finalStarR * 0.85f;
    const REAL kX0 = cx - lockW * 0.5f;
    const REAL kY0 = cy - kH * 0.5f;
    const REAL starDstX = kX0 + kW * 1.00f;
    const REAL starDstY = kY0 + kH * 0.46f;

    auto evalCubic = [](PointF p0, PointF p1, PointF p2, PointF p3, float u) {
        float v = 1.0f - u;
        float b0 = v * v * v, b1 = 3.0f * v * v * u, b2 = 3.0f * v * u * u, b3 = u * u * u;
        return PointF(b0 * p0.X + b1 * p1.X + b2 * p2.X + b3 * p3.X,
                      b0 * p0.Y + b1 * p1.Y + b2 * p2.Y + b3 * p3.Y);
    };

    // 3. K vector reveal (t >= 0.48)
    if (t >= 0.48f) {
        float kp = Clamp01((t - 0.48f) / 0.16f);
        float kScale = 0.70f + 0.30f * EaseOutBack(kp, 1.35f);
        REAL kSlideX = Lerp(-18.0f * s, 0.0f, EaseOutQuint(kp));
        float kAlpha = SmoothStep(0.48f, 0.56f, t) * fadeOut;
        REAL kCx = kX0 + kW * 0.5f + kSlideX;
        REAL kCy = kY0 + kH * 0.5f;

        GraphicsState st = g.Save();
        g.TranslateTransform(kCx, kCy);
        g.ScaleTransform(kScale, kScale);
        DrawVectorK(g, -kW * 0.5f, -kH * 0.5f, kW, kH, mkCol(kAlpha, 255, 255, 255));
        g.Restore(st);
    }

    // 4. Sweeping 3-arc trim-path breakaway & Star lock-in (t = 0.43 .. 0.72+)
    if (t >= 0.43f) {
        Pen linePen(mkCol(0.84f * fadeOut, 232, 230, 244), std::max(1.4f, 1.8f * s));
        linePen.SetStartCap(LineCapRound);
        linePen.SetEndCap(LineCapRound);
        linePen.SetLineJoin(LineJoinRound);

        // Arc 1 & Arc 2 accent shards along lower-left and lower-right curves
        if (t <= 0.75f) {
            float uHeadA = EaseInOutCubic(Clamp01((t - 0.43f) / 0.25f));
            float uTailA = EaseInOutCubic(Clamp01((t - 0.48f) / 0.23f));
            auto evalArc1 = [&](float u) {
                return evalCubic(PointF(cx, cy),
                                 PointF(cx - 115.0f * s, cy + 55.0f * s),
                                 PointF(cx - 150.0f * s, cy - 65.0f * s),
                                 PointF(kX0 + kW * 0.20f, kY0 + kH * 0.88f), u);
            };
            auto evalArc2 = [&](float u) {
                return evalCubic(PointF(cx, cy),
                                 PointF(cx + 125.0f * s, cy + 75.0f * s),
                                 PointF(cx + 170.0f * s, cy - 45.0f * s),
                                 PointF(kX0 + kW * 0.85f, kY0 + kH * 0.90f), u);
            };
            DrawTrimCurve(g, evalArc1, uTailA, uHeadA, linePen);
            DrawTrimCurve(g, evalArc2, uTailA, uHeadA, linePen);

            float shardFade = 1.0f - SmoothStep(0.60f, 0.68f, t);
            if (shardFade > 0.01f) {
                REAL sr = Lerp(baseR * 0.56f, finalStarR * 0.55f, uHeadA) * shardFade;
                Color sL = mkCol(shardFade * fadeOut, 255, 46, 136);
                Color sR = mkCol(shardFade * fadeOut, 255, 162, 76);
                PointF p1 = evalArc1(uHeadA), p2 = evalArc2(uHeadA);
                DrawTwoToneStar(g, p1.X, p1.Y, sr, -uHeadA * 4.5f, sL, sR);
                DrawTwoToneStar(g, p2.X, p2.Y, sr, uHeadA * 4.5f, sL, sR);
            }
        }

        // Arc 0: lead 5-point Star sweeps over top and locks into K's pocket
        auto evalArc0 = [&](float u) {
            return evalCubic(PointF(cx, cy),
                             PointF(cx - 145.0f * s, cy - 115.0f * s),
                             PointF(cx + 155.0f * s, cy - 120.0f * s),
                             PointF(starDstX, starDstY), u);
        };
        if (t < 0.72f) {
            float uHead = EaseInOutCubic(Clamp01((t - 0.43f) / 0.29f));
            float uTail = EaseInOutCubic(Clamp01((t - 0.48f) / 0.26f));
            DrawTrimCurve(g, evalArc0, uTail, uHead, linePen);
            PointF sp = evalArc0(uHead);
            REAL sr = Lerp(baseR * 0.85f, finalStarR, uHead);
            DrawTwoToneStar(g, sp.X, sp.Y, sr, Lerp(0.0f, 6.283185f, uHead),
                            mkCol(fadeOut, 255, 46, 136), mkCol(fadeOut, 255, 162, 76));
        } else {
            if (t < 0.77f) {
                float uTail = EaseInOutCubic(Clamp01((t - 0.48f) / 0.26f));
                DrawTrimCurve(g, evalArc0, uTail, 1.0f, linePen);
            }
            float bounce = (t < 0.79f) ? (1.0f + 0.14f * std::sin(3.1415926f * (t - 0.72f) / 0.07f)) : 1.0f;
            DrawTwoToneStar(g, starDstX, starDstY, finalStarR * bounce, 0.0f,
                            mkCol(fadeOut, 255, 46, 136), mkCol(fadeOut, 255, 162, 76));
            if (t < 0.81f) {
                float rp = Clamp01((t - 0.72f) / 0.09f);
                REAL pr = Lerp(finalStarR * 0.90f, finalStarR * 1.85f, EaseOutCubic(rp));
                Pen pulsePen(mkCol(0.62f * (1.0f - rp) * fadeOut, 255, 255, 255), std::max(1.2f, 1.6f * s));
                g.DrawEllipse(&pulsePen, starDstX - pr, starDstY - pr, pr * 2.0f, pr * 2.0f);
            }
        }
    }

    // 5. Crisp white KOZMOS wordmark popping in letter-by-letter (t >= 0.64)
    if (t >= 0.64f) {
        FontFamily hf(L"Segoe UI Black");
        Font capF(&hf, 13.5f * s, FontStyleRegular, UnitPoint);
        StringFormat tf(StringFormat::GenericTypographic());
        tf.SetFormatFlags(tf.GetFormatFlags() | StringFormatFlagsNoWrap);
        const wchar_t* wm = L"KOZMOS";
        REAL cw[6]{};
        REAL ch = capF.GetHeight(&g);
        REAL tr = 7.5f * s, tw = 0.0f;
        for (int i = 0; i < 6; ++i) {
            RectF r;
            g.MeasureString(&wm[i], 1, &capF, PointF(0, 0), &tf, &r);
            cw[i] = r.Width;
            tw += cw[i];
        }
        tw += tr * 5.0f;
        REAL wx = cx - tw * 0.5f;
        REAL wy = kY0 + kH + 22.0f * s;

        for (int i = 0; i < 6; ++i) {
            float tStart = 0.64f + i * 0.020f;
            if (t >= tStart) {
                float lp = Clamp01((t - tStart) / 0.11f);
                float lScale = 0.35f + 0.65f * EaseOutBack(lp, 1.7f);
                REAL lDy = Lerp(10.0f * s, 0.0f, EaseOutCubic(lp));
                float lAlpha = SmoothStep(0.0f, 0.35f, lp) * fadeOut;

                SolidBrush wb(mkCol(lAlpha, 255, 255, 255));
                REAL gcx = wx + cw[i] * 0.5f;
                REAL gcy = wy + ch * 0.5f + lDy;
                GraphicsState st = g.Save();
                g.TranslateTransform(gcx, gcy);
                g.ScaleTransform(lScale, lScale);
                g.DrawString(&wm[i], 1, &capF, PointF(-cw[i] * 0.5f, -ch * 0.5f), &tf, &wb);
                g.Restore(st);
            }
            wx += cw[i] + tr;
        }
    }

    if (skipHint && *skipHint && t > 0.18f) {
        FontFamily sf(L"Segoe UI Semibold");
        Font hintF(&sf, std::max(8.8f, 9.0f * s), FontStyleRegular, UnitPoint);
        SolidBrush hb(mkCol(0.50f * SmoothStep(0.18f, 0.36f, t) * fadeOut, 230, 228, 242));
        StringFormat sfC;
        sfC.SetAlignment(StringAlignmentCenter);
        g.DrawString(skipHint, -1, &hintF, RectF(0.0f, sh - 36.0f * s, sw, 24.0f * s), &sfC, &hb);
    }
}

}  // namespace kzfx
