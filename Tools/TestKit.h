// Synthetic test loops shared by EngineTest and BrkTest: kick, bass in F#, hats, snare, chords.
#pragma once
#include "BreakdownEngine.h"
#include <cmath>
#include <random>

namespace testkit
{
using namespace bdm;
inline const double PI = 3.14159265358979323846;

struct Kit { Audio kick, bass, hats, snare, snareHit, music; };

inline Kit makeKit (double sr, double bpm)
{
    const double spb = 60.0 / bpm * sr, bar = spb * 4;
    Kit k;
    std::mt19937 rng (7);
    std::uniform_real_distribution<float> nz (-1.f, 1.f);
    // kick: 1 bar, four-on-the-floor
    k.kick.resize ((int) std::lround (bar));
    for (int b = 0; b < 4; ++b)
    {
        double ph = 0;
        for (int i = 0; i < (int) (sr * 0.25); ++i)
        {
            const double t = i / sr, f = 50 + 120 * std::exp (-t * 30);
            ph += 2 * PI * f / sr;
            const int p = (int) (b * spb) + i;
            k.kick.ch[0][(size_t) p] = k.kick.ch[1][(size_t) p] = (float) (0.9 * std::sin (ph) * std::exp (-t * 12));
        }
    }
    // bass: 1 bar, F#1 for 3 beats, A1 for 1 beat
    k.bass.resize ((int) std::lround (bar));
    for (int i = 0; i < k.bass.size(); ++i)
    {
        const double f = i < 3 * spb ? 46.25 : 55.0, t = i / sr;
        double y = 0;
        for (int h = 1; h <= 6; ++h) y += std::sin (2 * PI * f * h * t) / h;
        k.bass.ch[0][(size_t) i] = k.bass.ch[1][(size_t) i] = (float) (0.35 * y);
    }
    // hats: 16ths
    k.hats.resize ((int) std::lround (bar));
    for (int n = 0; n < 16; ++n)
        for (int i = 0; i < (int) (sr * 0.03); ++i)
        {
            const int p = (int) (n * spb / 4) + i;
            const float v = 0.3f * nz (rng) * (float) std::exp (-i / (sr * 0.008));
            k.hats.ch[0][(size_t) p] = v;
            k.hats.ch[1][(size_t) p] = v * 0.8f;
        }
    // snare: beats 2 and 4
    k.snare.resize ((int) std::lround (bar));
    for (int b : { 1, 3 })
        for (int i = 0; i < (int) (sr * 0.18); ++i)
        {
            const int p = (int) (b * spb) + i;
            const float v = (float) ((0.5 * nz (rng) + 0.4 * std::sin (2 * PI * 200 * i / sr)) * std::exp (-i / (sr * 0.05)));
            k.snare.ch[0][(size_t) p] = k.snare.ch[1][(size_t) p] = v;
        }
    k.snareHit.resize ((int) (sr * 0.2));
    for (int i = 0; i < k.snareHit.size(); ++i) k.snareHit.ch[0][(size_t) i] = k.snareHit.ch[1][(size_t) i] = k.snare.ch[0][(size_t) ((int) spb + i)];
    // music: 4 bars of chords (F#m, D, A, E)
    const double chords[4][3] = { { 185.0, 220.0, 277.2 }, { 146.8, 185.0, 220.0 }, { 220.0, 277.2, 329.6 }, { 164.8, 207.7, 246.9 } };
    k.music.resize ((int) std::lround (bar * 4));
    for (int i = 0; i < k.music.size(); ++i)
    {
        const int c = std::min (3, (int) (i / bar));
        double y = 0;
        for (double f : chords[c]) y += std::sin (2 * PI * f * i / sr) + 0.3 * std::sin (2 * PI * 2 * f * i / sr);
        k.music.ch[0][(size_t) i] = (float) (0.12 * y);
        k.music.ch[1][(size_t) i] = (float) (0.12 * y * 0.95);
    }
    return k;
}

} // namespace testkit
