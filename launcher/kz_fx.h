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

static inline void DrawShimmerHollowKStar(Gdiplus::Graphics& g, Gdiplus::REAL cx, Gdiplus::REAL cy,
                                          Gdiplus::REAL logoH, Gdiplus::REAL s,
                                          float shimmerPhase, float alpha01) {
    using namespace Gdiplus;
    if (alpha01 <= 0.005f) return;

    auto mkCol = [&](float a01, int r, int gr, int b) {
        BYTE a = static_cast<BYTE>(std::max(0, std::min(255, static_cast<int>(255.0f * Clamp01(a01)))));
        return Color(a, static_cast<BYTE>(r), static_cast<BYTE>(gr), static_cast<BYTE>(b));
    };

    const REAL h = logoH;
    const REAL w = logoH * 1.06f;
    const REAL x0 = cx - w * 0.5f;
    const REAL y0 = cy - h * 0.5f;

    // Slight forward italic shear around emblem center
    auto slantPt = [&](float u, float v) -> PointF {
        REAL px = x0 + u * w;
        REAL py = y0 + v * h;
        REAL dx = (0.5f - v) * h * 0.19f;
        return PointF(px + dx, py);
    };

    // 1. Hollow bold italic K silhouette (12 vertices, clean single outer loop)
    PointF kPts[12] = {
        slantPt(0.06f, 0.04f),  // top-left stem
        slantPt(0.31f, 0.04f),  // top-right stem
        slantPt(0.31f, 0.41f),  // inner notch upper
        slantPt(0.62f, 0.04f),  // upper arm inner top
        slantPt(0.92f, 0.04f),  // upper arm outer top
        slantPt(0.49f, 0.51f),  // crotch vertex right
        slantPt(0.73f, 0.80f),  // leg outer knee (leaves V-pocket open for star)
        slantPt(0.55f, 0.96f),  // leg bottom outer
        slantPt(0.34f, 0.65f),  // leg inner upper
        slantPt(0.31f, 0.69f),  // inner notch lower
        slantPt(0.31f, 0.96f),  // stem bottom-right
        slantPt(0.06f, 0.96f),  // stem bottom-left
    };

    GraphicsPath kPath;
    kPath.AddPolygon(kPts, 12);

    // 2. Hollow 5-point star tucked into the lower-right V-pocket
    const PointF sc = slantPt(0.79f, 0.72f);
    const REAL outerR = h * 0.235f;
    const REAL innerR = h * 0.098f;
    const float rotOffset = -1.5707963f + 0.14f;  // subtle dynamic tilt
    PointF starPts[10];
    for (int i = 0; i < 10; ++i) {
        float ang = rotOffset + i * 0.6283185f;  // 36 deg step
        REAL r = (i % 2 == 0) ? outerR : innerR;
        starPts[i] = PointF(sc.X + std::cos(ang) * r, sc.Y + std::sin(ang) * r);
    }
    GraphicsPath starPath;
    starPath.AddPolygon(starPts, 10);

    // Pass 1: Base dark-silver metallic outline
    Pen basePen(mkCol(alpha01 * 0.92f, 58, 63, 74), std::max(1.6f, 2.2f * s));
    basePen.SetLineJoin(LineJoinRound);
    g.DrawPath(&basePen, &kPath);
    g.DrawPath(&basePen, &starPath);

    // Animated diagonal metallic sheen sweeping smoothly across the outline
    float ph = std::fmod(shimmerPhase, 1.0f);
    if (ph < 0.0f) ph += 1.0f;
    REAL sweepCenter = Lerp(x0 - w * 0.90f, x0 + w * 1.90f, ph);
    REAL bandHalf = w * 0.48f;
    REAL bandY = h * 0.34f;
    PointF gp1(sweepCenter - bandHalf, cy - bandY);
    PointF gp2(sweepCenter + bandHalf, cy + bandY);

    // Pass 2: Soft liquid-light bloom along outline stroke
    {
        LinearGradientBrush glowBrush(gp1, gp2, Color(0, 223, 170, 98), Color(0, 223, 170, 98));
        Color gCols[5] = {
            Color(0, 223, 170, 98),
            mkCol(alpha01 * 0.30f, 223, 170, 98),
            mkCol(alpha01 * 0.48f, 255, 252, 244),
            mkCol(alpha01 * 0.30f, 223, 170, 98),
            Color(0, 223, 170, 98),
        };
        REAL gPos[5] = {0.0f, 0.32f, 0.50f, 0.68f, 1.0f};
        glowBrush.SetInterpolationColors(gCols, gPos, 5);
        glowBrush.SetWrapMode(WrapModeTileFlipX);

        Pen glowPen(&glowBrush, std::max(3.6f, 5.2f * s));
        glowPen.SetLineJoin(LineJoinRound);
        g.DrawPath(&glowPen, &kPath);
        g.DrawPath(&glowPen, &starPath);
    }

    // Pass 3: Crisp bright metallic highlight pass
    {
        LinearGradientBrush sheenBrush(gp1, gp2, Color(0, 240, 213, 163), Color(0, 240, 213, 163));
        Color sCols[5] = {
            Color(0, 240, 213, 163),
            mkCol(alpha01 * 0.76f, 240, 213, 163),
            mkCol(alpha01 * 1.00f, 255, 255, 255),
            mkCol(alpha01 * 0.76f, 240, 213, 163),
            Color(0, 240, 213, 163),
        };
        REAL sPos[5] = {0.0f, 0.36f, 0.50f, 0.64f, 1.0f};
        sheenBrush.SetInterpolationColors(sCols, sPos, 5);
        sheenBrush.SetWrapMode(WrapModeTileFlipX);

        Pen sheenPen(&sheenBrush, std::max(1.7f, 2.35f * s));
        sheenPen.SetLineJoin(LineJoinRound);
        g.DrawPath(&sheenPen, &kPath);
        g.DrawPath(&sheenPen, &starPath);
    }
}

static inline void DrawIntroSplash(Gdiplus::Graphics& g, Gdiplus::Image* emblem,
                                   Gdiplus::REAL sw, Gdiplus::REAL sh, Gdiplus::REAL s,
                                   float t, const wchar_t* skipHint = L"Atlamak i\u00E7in t\u0131kla") {
    using namespace Gdiplus;
    (void)emblem;
    g.SetSmoothingMode(SmoothingModeAntiAlias);
    g.SetTextRenderingHint(TextRenderingHintClearTypeGridFit);
    g.SetInterpolationMode(InterpolationModeHighQualityBicubic);

    t = Clamp01(t);
    float fadeOut = 1.0f - SmoothStep(0.90f, 1.0f, t);
    if (fadeOut <= 0.005f) return;

    auto mkCol = [&](float alpha01, int r, int gr, int b) {
        BYTE a = static_cast<BYTE>(std::max(0, std::min(255, static_cast<int>(255.0f * Clamp01(alpha01)))));
        return Color(a, static_cast<BYTE>(r), static_cast<BYTE>(gr), static_cast<BYTE>(b));
    };

    // Pure pitch-black Rockstar-style backdrop
    SolidBrush bg(mkCol(fadeOut, 5, 6, 8));
    g.FillRectangle(&bg, 0.0f, 0.0f, sw, sh);

    const REAL cx = sw * 0.5f;
    const REAL cy = sh * 0.40f;

    const float markAlpha = SmoothStep(0.0f, 0.16f, t) * fadeOut;
    const REAL settle = Lerp(0.96f, 1.0f, EaseOutCubic(Clamp01(t / 0.28f)));
    DrawShimmerHollowKStar(g, cx, cy, 112.0f * s * settle, s, t * 2.15f, markAlpha);

    const float uiAlpha = SmoothStep(0.05f, 0.22f, t) * fadeOut;

    const wchar_t* bodyFam = L"Segoe UI";
    {
        FontFamily test(L"Segoe UI Variable Display");
        if (test.GetLastStatus() == Ok && test.IsAvailable()) bodyFam = L"Segoe UI Variable Display";
    }
    FontFamily bf(bodyFam);
    Font loadF(&bf, std::max(10.5f, 11.5f * s), FontStyleBold, UnitPoint);
    StringFormat sfC;
    sfC.SetAlignment(StringAlignmentCenter);

    int dotCount = (static_cast<int>(t * 10.0f) % 3) + 1;
    std::wstring loadTxt = L"Kozmos ba\u015Flat\u0131l\u0131yor";
    for (int i = 0; i < dotCount; ++i) loadTxt += L".";

    const REAL textY = cy + 84.0f * s;
    SolidBrush lb(mkCol(uiAlpha, 242, 244, 248));
    g.DrawString(loadTxt.c_str(), -1, &loadF, RectF(cx - 220.0f * s, textY, 440.0f * s, 26.0f * s), &sfC, &lb);

    // Sleek Rockstar-style rounded pill progress bar (#1B1F29 track + #E5A024 fill)
    const REAL barW = 320.0f * s;
    const REAL barH = std::max(7.0f, 9.5f * s);
    const REAL barX = cx - barW * 0.5f;
    const REAL barY = textY + 34.0f * s;

    auto fillPill = [&](REAL x, REAL y, REAL w, REAL h, const Color& col) {
        if (w <= 0.5f) return;
        REAL r = h * 0.5f, dd = r * 2.0f;
        if (w < dd) { SolidBrush sb(col); g.FillEllipse(&sb, x, y, w, h); return; }
        GraphicsPath gp;
        gp.AddArc(x, y, dd, dd, 90, 180);
        gp.AddArc(x + w - dd, y, dd, dd, 270, 180);
        gp.CloseFigure();
        SolidBrush sb(col);
        g.FillPath(&sb, &gp);
    };

    fillPill(barX, barY, barW, barH, mkCol(uiAlpha, 27, 31, 41));
    float prog = EaseInOutCubic(Clamp01((t - 0.05f) / 0.80f));
    fillPill(barX, barY, barW * prog, barH, mkCol(uiAlpha, 229, 160, 36));

    if (skipHint && *skipHint && t > 0.22f) {
        Font hintF(&bf, std::max(7.8f, 8.2f * s), FontStyleRegular, UnitPoint);
        SolidBrush hb(mkCol(SmoothStep(0.22f, 0.40f, t) * fadeOut * 0.85f, 82, 89, 104));
        g.DrawString(skipHint, -1, &hintF, RectF(0.0f, sh - 34.0f * s, sw, 22.0f * s), &sfC, &hb);
    }
}

}  // namespace kzfx
