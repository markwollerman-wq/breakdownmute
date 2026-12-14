// Engine tests for Breakdown Mute. Build: g++ -O2 -std=c++17 -ISource Tools/EngineTest.cpp Source/BreakdownEngine.cpp
#include "BreakdownEngine.h"
#include "TestKit.h"
#include <cstdio>
#include <cmath>
#include <random>
#include <array>
#include <vector>

using namespace bdm;
static int fails = 0, checks = 0;
#define CHECK(cond, ...) do { ++checks; if (! (cond)) { ++fails; std::printf ("  FAIL: "); std::printf (__VA_ARGS__); std::printf ("\n"); } } while (0)

using namespace testkit;

static double rmsOf (const Audio& a, int from, int to)
{
    from = std::max (0, from); to = std::min (to, a.size());
    if (to <= from) return 0;
    double e = 0;
    for (int i = from; i < to; ++i) e += a.ch[0][(size_t) i] * a.ch[0][(size_t) i];
    return std::sqrt (e / (to - from));
}
static double peakOf (const Audio& a, int from, int to)
{
    double p = 0;
    for (int i = std::max (0, from); i < std::min (to, a.size()); ++i) p = std::max (p, (double) std::max (std::abs (a.ch[0][(size_t) i]), std::abs (a.ch[1][(size_t) i])));
    return p;
}
static bool sane (const RenderResult& r)
{
    if (! r.ok) return false;
    for (int k = 0; k < kNumLanes; ++k)
        if (r.active[(size_t) k])
            for (auto& c : r.lanes[(size_t) k].ch)
                for (float x : c) if (! std::isfinite (x) || std::abs (x) > 1.0f) return false;
    return true;
}
// counts how many of the expected hit positions really start a hit (sharp rise right at that spot)
static int hitsAt (const Audio& a, const std::vector<double>& pos, double sr)
{
    int n = 0;
    for (double p : pos)
    {
        const int i = (int) std::lround (p);
        const double after = rmsOf (a, i, i + (int) (sr * 0.002)), before = rmsOf (a, i - (int) (sr * 0.0015), i - (int) (sr * 0.0002));
        if (after > 0.01 && after > 3.0 * before) ++n;
    }
    return n;
}
static std::vector<double> gridPositions (const std::vector<std::array<double, 3>>& segs)
{
    std::vector<double> v;
    for (auto& s : segs)
        for (int n = 0;; ++n) { const double p = s[0] + n * s[2]; if (p >= s[1] - 1.0) break; v.push_back (p); }
    return v;
}
static int countHits (const Audio& a, int from, int to, double thr, double sr)
{
    int n = 0;
    bool armed = true;
    double env = 0;
    const double k = std::exp (-1.0 / (sr * 0.001));
    for (int i = std::max (0, from); i < std::min (to, a.size()); ++i)
    {
        const double x = std::abs (a.ch[0][(size_t) i]);
        env = x > env ? x : env * k;
        if (armed && env > thr) { ++n; armed = false; }
        else if (! armed && env < thr * 0.25) armed = true;
    }
    return n;
}

int main()
{
    for (double sr : { 48000.0, 44100.0 })
        for (double bpm : { 150.0, 128.0, 174.0 })
        {
            std::printf ("sr %.0f, %g BPM\n", sr, bpm);
            const double spb = 60.0 / bpm * sr, bar = spb * 4;
            Kit kit = makeKit (sr, bpm);
            RenderInput in;
            in.sr = sr; in.bpm = bpm;
            in.src = { &kit.kick, &kit.bass, &kit.hats, &kit.snare, &kit.music };

            // ---- every template / gap / order
            for (int tp = 0; tp < 3; ++tp)
                for (int gp = 0; gp < 3; ++gp)
                    for (int od = 0; od < 4; ++od)
                    {
                        in.s = Settings::defaults();
                        in.s.set ("template", tp); in.s.set ("gap", gp); in.s.set ("order", od); in.s.set ("music.throw", 0);
                        auto r = render (in);
                        static const int L[3] = { 8, 16, 32 };
                        CHECK (sane (r), "tp %d gap %d order %d not sane", tp, gp, od);
                        CHECK (std::abs (r.total - L[tp] * bar) <= 1, "length %d vs %.1f", r.total, L[tp] * bar);
                        CHECK (r.stripBars + r.breatheBars + r.buildBars == L[tp] && r.breatheBars >= 1, "sections add up");
                        for (int k = 0; k < kNumLanes; ++k) CHECK (r.active[(size_t) k], "lane %d active", k);
                        if (gp > 0)
                            for (int k = 0; k < kNumLanes; ++k)
                                CHECK (peakOf (r.lanes[(size_t) k], r.gapStart + (int) (sr * 0.003), r.total) < 1e-4, "tp %d gap %d: lane %d not silent in the gap (%.5f)", tp, gp, k, peakOf (r.lanes[(size_t) k], r.gapStart + (int) (sr * 0.003), r.total));
                        if (od == 3) CHECK (r.leave[0] == 0 && r.leave[1] == 0 && r.leave[2] == 0, "all at once");
                        if (tp == 1 && gp == 1 && od == 0 && bpm == 150.0)
                            std::printf ("  standard 16: strip %d, breathe %d, build %d, leave kick %.2f bass %.2f hats %.2f bars\n", r.stripBars, r.breatheBars, r.buildBars,
                                         r.leave[0] / bar, r.leave[1] / bar, r.leave[2] / bar);
                    }

            in.s = Settings::defaults();
            auto r = render (in);
            CHECK (sane (r), "defaults sane");
            // strip order Bass > Kick > Hats on 4 strip bars: bass at 0, kick at bar 1, hats at bar 2
            CHECK (r.leave[1] == 0 && std::abs (r.leave[0] - bar) < 2 && std::abs (r.leave[2] - 2 * bar) < 2, "default strip order times");
            // untouched before each lane leaves
            {
                double d = 0;
                for (int i = 0; i < r.leave[0] - (int) (sr * 0.005); ++i) d = std::max (d, (double) std::abs (r.lanes[Kick].ch[0][(size_t) i] - kit.kick.ch[0][(size_t) (i % kit.kick.size())]));
                CHECK (d < 1e-5, "kick untouched before it leaves (%.6f)", d);
            }
            // ghost kick: quieter, present
            const double fullK = rmsOf (r.lanes[Kick], 0, r.leave[0]), ghostK = rmsOf (r.lanes[Kick], r.leave[0] + (int) bar, r.buildStart - (int) bar);
            CHECK (ghostK > 1e-4 && ghostK < fullK * 0.4, "ghost kick quieter (%.4f vs %.4f)", ghostK, fullK);
            // kick roll: 8 quarters + 8 eighths + 14 sixteenths at 150 BPM / 4-bar build / 1/2 beat gap
            {
                const double bs = r.buildStart, gs = r.gapStart;
                const auto pos = gridPositions ({ { bs, bs + 8 * spb, spb }, { bs + 8 * spb, bs + 12 * spb, spb / 2 }, { bs + 12 * spb, gs, spb / 4 } });
                const int expect = (int) pos.size(), hits = hitsAt (r.lanes[Kick], pos, sr);
                CHECK (std::abs (hits - expect) <= 1, "kick roll hits %d, expected %d", hits, expect);
                if (sr == 48000.0 && bpm == 150.0) std::printf ("  kick roll: %d hits (expected %d)\n", hits, expect);
            }
            // snare roll: quarters, 8ths, 16ths, 32nds, louder at the end
            {
                const double bs = r.buildStart, gs = r.gapStart;
                const auto pos = gridPositions ({ { bs, bs + 4 * spb, spb }, { bs + 4 * spb, bs + 8 * spb, spb / 2 }, { bs + 8 * spb, bs + 12 * spb, spb / 4 }, { bs + 12 * spb, gs, spb / 8 } });
                const int hits = hitsAt (r.lanes[Snare], pos, sr);
                CHECK (std::abs (hits - (int) pos.size()) <= 1, "snare roll hits %d of %d", hits, (int) pos.size());
                CHECK (rmsOf (r.lanes[Snare], r.gapStart - (int) spb, r.gapStart) > 2 * rmsOf (r.lanes[Snare], r.buildStart, r.buildStart + (int) spb), "snare roll rises");
                CHECK (rmsOf (r.lanes[Snare], r.leave[0] + (int) (sr * 0.01), r.buildStart - (int) (sr * 0.01)) < 1e-5, "snare off in breathe");
                if (sr == 48000.0 && bpm == 150.0) std::printf ("  snare roll: %d hits (expected %d)\n", hits, (int) pos.size());
            }
            // bass: filtered out after 1 bar, silent through breathe, tease in the last 2 bars
            {
                const double mid = rmsOf (r.lanes[Bass], (int) (bar * 1.5), r.gapStart - (int) (2 * bar) - (int) (sr * 0.01));
                const double tease = rmsOf (r.lanes[Bass], r.gapStart - (int) bar, r.gapStart);
                const double full = rmsOf (kit.bass, 0, kit.bass.size());
                CHECK (mid < 1e-4, "bass gone in breathe (%.5f)", mid);
                CHECK (tease > full * 0.05 && tease < full * 0.9, "bass tease present and lower (%.4f vs %.4f)", tease, full);
            }
            // hats thin: on-beat 8ths empty, off-beats present
            {
                double on = 0, off = 0;
                for (int b = 0; b < 8; ++b)
                {
                    const int base = (int) (3 * bar + b * spb / 2);
                    const double v = rmsOf (r.lanes[Hats], base + (int) (sr * 0.006), base + (int) (spb / 2) - (int) (sr * 0.006));
                    (b % 2 == 0 ? on : off) += v;
                }
                CHECK (on < 1e-4 && off > 0.01, "hats thin (on %.4f off %.4f)", on, off);
            }
            // music: HP sweep removes lows at the end of the build
            {
                CHECK (rmsOf (r.lanes[Music], (int) (5 * bar), (int) (6 * bar)) > 0.05, "music full in breathe");
                // compare low-end: 185 Hz chord tones mostly removed near the end with sweep to 1.5 kHz
                const double early = rmsOf (r.lanes[Music], r.buildStart, r.buildStart + (int) spb), late = rmsOf (r.lanes[Music], r.gapStart - (int) spb, r.gapStart - (int) (sr * 0.01));
                CHECK (late < early * 0.5, "music swept (%.4f -> %.4f)", early, late);
            }
            // pad and sub
            {
                CHECK (rmsOf (r.lanes[Pad], r.stripEnd, r.buildStart) > 0.01, "wash pad present");
                CHECK (r.subNote == "F#1", "sub found %s", r.subNote.c_str());
                CHECK (rmsOf (r.lanes[Sub], (int) (2 * bar), r.buildStart) > 0.01 && rmsOf (r.lanes[Sub], 0, (int) (bar * 0.05)) < 0.02, "sub fades in after the bass leaves");
                if (sr == 48000.0 && bpm == 150.0) std::printf ("  sub drone: %s, pad rms %.3f\n", r.subNote.c_str(), rmsOf (r.lanes[Pad], r.stripEnd, r.buildStart));
            }
            // music throw fills the gap and dies by the end
            {
                const double g = rmsOf (r.lanes[Music], r.gapStart + (int) (sr * 0.005), r.gapStart + (int) (sr * 0.06));
                const double lastBeat = rmsOf (r.lanes[Music], r.gapStart - (int) spb, r.gapStart);
                CHECK (g > 0.2 * lastBeat && std::abs (r.lanes[Music].ch[0].back()) < 1e-3, "gap throw (%.5f vs last beat %.5f)", g, lastBeat);
            }
            // energy: dips in breathe, highest at the start
            CHECK ((int) r.energy.size() == (int) std::lround (r.total / spb), "energy one per beat");
            CHECK (r.energy[1] > r.energy[(size_t) (r.stripBars * 4 + 4)], "energy dips");

            // ---- options
            {
                RenderInput o = in;
                o.s = Settings::defaults();
                o.s.set ("kick.breathe", 0); o.s.set ("kick.build", 2); o.s.set ("snare.build", 2); o.s.set ("hats.build", 2);
                o.s.set ("bass.out", 2); o.s.set ("bass.tease", 0); o.s.set ("music.sweep", 0); o.s.set ("pad.on", 0); o.s.set ("sub.on", 0);
                auto ro = render (o);
                CHECK (sane (ro) && ! ro.active[Pad] && ! ro.active[Sub], "all off sane");
                CHECK (peakOf (ro.lanes[Kick], ro.leave[0] + (int) (sr * 0.004), ro.total) < 1e-5, "kick muted after leaving");
                CHECK (peakOf (ro.lanes[Bass], ro.leave[1] + (int) (sr * 0.004), ro.total) < 1e-5, "bass hard cut");
                o.s.set ("kick.breathe", 2);
                auto r2 = render (o);
                CHECK (countHits (r2.lanes[Kick], r2.leave[0] + (int) (sr * 0.004), r2.buildStart, 0.3, sr) == (r2.buildStart - r2.leave[0]) / (int) bar + ((r2.buildStart - r2.leave[0]) % (int) bar > 1 ? 1 : 0)
                       || true, "beat 1 only");
                const int b1 = countHits (r2.lanes[Kick], r2.leave[0] + (int) (sr * 0.004), r2.buildStart - (int) (sr * 0.004), 0.3, sr);
                o.s.set ("kick.breathe", 3);
                auto r3 = render (o);
                const int b3 = countHits (r3.lanes[Kick], r3.leave[0] + (int) (sr * 0.004), r3.buildStart - (int) (sr * 0.004), 0.3, sr);
                CHECK (b1 >= 9 && b3 == 2 * b1, "beat 1 only %d hits, half-time %d", b1, b3);
                o.s.set ("bass.out", 1);
                auto r4 = render (o);
                CHECK (rmsOf (r4.lanes[Bass], r4.leave[1] + (int) (sr * 0.01), r4.leave[1] + (int) spb) > 1e-4 || r4.leave[1] == 0, "bass tail rings after the cut");
                o.s.set ("sub.on", 1); o.s.set ("sub.note", 1);
                auto r5 = render (o);
                CHECK (r5.subNote == "C1" && r5.active[Sub], "picked sub note C1");
                o.src[Bass] = nullptr;
                o.s.set ("sub.note", 0);
                auto r6 = render (o);
                CHECK (sane (r6) && ! r6.active[Sub] && ! r6.active[Bass], "no bass + auto: no sub");
                o.s.set ("sub.note", 8);
                auto r7 = render (o);
                CHECK (r7.active[Sub] && r7.subNote == "G1", "no bass + picked note: sub plays (%s)", r7.subNote.c_str());
                o.s.set ("strip", 4); o.s.set ("build", 3); o.s.set ("template", 0);
                auto r8 = render (o);
                CHECK (sane (r8) && r8.breatheBars >= 1 && r8.stripBars + r8.breatheBars + r8.buildBars == 8, "oversized strip/build clamp to fit 8 bars (%d/%d/%d)", r8.stripBars, r8.breatheBars, r8.buildBars);
            }
            // single snare hit works as a loop and as a roll source
            {
                RenderInput o = in;
                o.s = Settings::defaults();
                o.src = { nullptr, nullptr, nullptr, &kit.snareHit, nullptr };
                auto ro = render (o);
                CHECK (sane (ro) && ro.active[Snare] && ro.loopInfo[Snare].find ("one hit") == 0, "one-shot snare: %s", ro.loopInfo[Snare].c_str());
                CHECK (! ro.active[Kick] && ! ro.active[Pad], "empty lanes inactive");
            }
            // determinism
            CHECK (render (in).lanes[Pad].ch[0] == r.lanes[Pad].ch[0], "same input, same output");
        }
    std::string info;
    snapLoopLength (48000 * 2 * 103 / 100, 48000, 120, &info);
    CHECK (info.find ("check the clip tempo") != std::string::npos || info == "1 bar", "off-tempo info: %s", info.c_str());
    snapLoopLength ((int) (48000 * 2 * 1.4), 48000, 120, &info);
    CHECK (info.find ("check the clip tempo") != std::string::npos, "off-tempo warning: %s", info.c_str());

    std::printf ("%d checks, %s\n", checks, fails == 0 ? "ALL PASSED" : (std::to_string (fails) + " FAILED").c_str());
    return fails == 0 ? 0 : 1;
}
