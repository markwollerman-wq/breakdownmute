// Breakdown Mute (WOLLER) - offline breakdown renderer.
#include "BreakdownEngine.h"
#include <cmath>
#include <cstdio>

namespace bdm
{
namespace
{
constexpr double kPi = 3.14159265358979323846;

inline float dbToGain (double db) { return (float) std::pow (10.0, db / 20.0); }

// ---------------------------------------------------------------- filters
struct Biquad
{
    double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
    void set (bool highpass, double f, double q, double sr)
    {
        f = std::clamp (f, 10.0, sr * 0.45);
        const double w = 2.0 * kPi * f / sr, cw = std::cos (w), al = std::sin (w) / (2.0 * q), a0 = 1.0 + al;
        if (highpass) { b0 = (1 + cw) / 2; b1 = -(1 + cw); b2 = (1 + cw) / 2; }
        else          { b0 = (1 - cw) / 2; b1 = 1 - cw;    b2 = (1 - cw) / 2; }
        b0 /= a0; b1 /= a0; b2 /= a0; a1 = -2.0 * cw / a0; a2 = (1.0 - al) / a0;
    }
    float process (float x)
    {
        const double y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2;
        z2 = b2 * x - a2 * y;
        return (float) y;
    }
};

// 24 dB/oct filter whose cutoff follows a function of time (updated every 16 samples)
template <typename FreqFn>
void sweepFilter (const Audio& in, Audio& out, int from, int to, bool highpass, FreqFn freqAt, double sr)
{
    from = std::max (0, from);
    to = std::min (to, in.size());
    for (int c = 0; c < 2; ++c)
    {
        Biquad f1, f2;
        const int warm = std::max (0, from - 2048);   // let the filter settle before the part we keep
        for (int i = warm; i < to; ++i)
        {
            if ((i - warm) % 16 == 0)
            {
                const double f = freqAt (std::max (i, from));
                f1.set (highpass, f, 0.7071, sr);
                f2.set (highpass, f, 0.7071, sr);
            }
            const float y = f2.process (f1.process (in.ch[c][(size_t) i]));
            if (i >= from) out.ch[c][(size_t) i] = y;
        }
    }
}

void staticFilter (const Audio& in, Audio& out, bool highpass, double f, double sr, int from = 0, int to = -1)
{
    sweepFilter (in, out, from, to < 0 ? in.size() : to, highpass, [f] (int) { return f; }, sr);
}

// ---------------------------------------------------------------- reverb (Freeverb style)
class Reverb
{
public:
    Reverb (double sr, double room, double damp)
    {
        static const int combT[8] = { 1116, 1188, 1277, 1356, 1422, 1491, 1557, 1617 };
        static const int apT[4] = { 556, 441, 341, 225 };
        const double sc = sr / 44100.0;
        fb = 0.7 + 0.28 * std::clamp (room, 0.0, 1.0);
        dmp = std::clamp (damp, 0.0, 0.95);
        for (int c = 0; c < 2; ++c)
        {
            for (int k = 0; k < 8; ++k) comb[c][k].assign ((size_t) std::max (8, (int) ((combT[k] + c * 23) * sc)), 0.0f);
            for (int k = 0; k < 4; ++k) ap[c][k].assign ((size_t) std::max (8, (int) ((apT[k] + c * 23) * sc)), 0.0f);
        }
    }
    float tick (int c, float x)
    {
        const float in = x * 0.015f;
        float out = 0.0f;
        for (int k = 0; k < 8; ++k)
        {
            auto& buf = comb[c][k];
            int& p = combPos[c][k];
            const float y = buf[(size_t) p];
            store[c][k] = (float) (y * (1.0 - dmp) + store[c][k] * dmp);
            buf[(size_t) p] = in + (float) (store[c][k] * fb);
            if (++p >= (int) buf.size()) p = 0;
            out += y;
        }
        for (int k = 0; k < 4; ++k)
        {
            auto& buf = ap[c][k];
            int& p = apPos[c][k];
            const float b = buf[(size_t) p];
            const float y = -out + b;
            buf[(size_t) p] = out + b * 0.5f;
            if (++p >= (int) buf.size()) p = 0;
            out = y;
        }
        return out;
    }

private:
    double fb, dmp;
    std::vector<float> comb[2][8], ap[2][4];
    int combPos[2][8] {}, apPos[2][4] {};
    float store[2][8] {};
};

// ---------------------------------------------------------------- windows (crossfades between sections)
inline double smooth (double u) { u = std::clamp (u, 0.0, 1.0); return u * u * (3.0 - 2.0 * u); }

// adds src * window(a..b) into out. Fades are centred on a and b so neighbouring sections sum to 1.
void addWindowed (Audio& out, const Audio& src, double a, double fa, double b, double fb, int total, float gain = 1.0f)
{
    if (src.size() == 0 || b <= a) return;
    const int i0 = std::max (0, (int) std::floor (a - fa / 2));
    const int i1 = std::min ({ total, src.size(), (int) std::ceil (b + fb / 2) });
    for (int i = i0; i < i1; ++i)
    {
        double w = 1.0;
        if (a > 0.0) w *= fa > 0 ? smooth ((i - a) / fa + 0.5) : (i >= a ? 1.0 : 0.0);
        if (b < total) w *= fb > 0 ? 1.0 - smooth ((i - b) / fb + 0.5) : (i < b ? 1.0 : 0.0);
        if (w <= 0.0) continue;
        out.ch[0][(size_t) i] += (float) (src.ch[0][(size_t) i] * w * gain);
        out.ch[1][(size_t) i] += (float) (src.ch[1][(size_t) i] * w * gain);
    }
}

// ---------------------------------------------------------------- loops and hits
Audio tile (const Audio& loop, int loopLen, int total)
{
    Audio out;
    out.resize (total);
    if (loop.size() == 0 || loopLen <= 0) return out;
    for (int c = 0; c < 2; ++c)
        for (int i = 0; i < total; ++i)
        {
            const int j = i % loopLen;
            out.ch[c][(size_t) i] = j < loop.size() ? loop.ch[c][(size_t) j] : 0.0f;
        }
    return out;
}

std::vector<float> envelope (const Audio& a, double sr)
{
    std::vector<float> e ((size_t) a.size());
    const double k = std::exp (-1.0 / (sr * 0.001));
    double v = 0.0;
    for (int i = 0; i < a.size(); ++i)
    {
        const double x = std::max (std::abs (a.ch[0][(size_t) i]), std::abs (a.ch[1][(size_t) i]));
        v = x > v ? x : k * v + (1.0 - k) * x;
        e[(size_t) i] = (float) v;
    }
    return e;
}

// one hit (from the first transient up to the next one, max ~1 beat)
Audio extractHit (const Audio& loop, double sr, double spb)
{
    Audio hit;
    if (loop.size() == 0) return hit;
    const auto env = envelope (loop, sr);
    float pk = 0.0f;
    for (float v : env) pk = std::max (pk, v);
    if (pk < 1e-5f) return hit;
    int on = 0;
    while (on < (int) env.size() && env[(size_t) on] < 0.3f * pk) ++on;
    on = std::max (0, on - (int) (sr * 0.0005));
    int end = std::min (loop.size(), on + (int) (spb * 0.9));
    bool dropped = false;
    for (int i = on + (int) (sr * 0.04); i < end; ++i)
    {
        if (env[(size_t) i] < 0.15f * pk) dropped = true;
        else if (dropped && env[(size_t) i] > 0.3f * pk) { end = std::max (on + 16, i - (int) (sr * 0.001)); break; }
    }
    const int n = end - on;
    hit.resize (n);
    const int fo = std::max (16, std::min (n / 6, (int) (sr * 0.02)));
    for (int c = 0; c < 2; ++c)
        for (int i = 0; i < n; ++i)
        {
            float g = 1.0f;
            if (i > n - fo) g = (float) (n - i) / (float) fo;
            hit.ch[c][(size_t) i] = loop.ch[c][(size_t) (on + i)] * g;
        }
    return hit;
}

// plays hits on a grid that gets faster section by section, rising in volume (and optionally pitch)
struct RollSeg { double start, end, interval; };

void renderRoll (Audio& out, const Audio& hit, const std::vector<RollSeg>& segs, double start, double end,
                 double db0, double db1, double riseSt, double sr)
{
    if (hit.size() == 0 || end <= start) return;
    const int fo = (int) (sr * 0.002);
    for (auto& sg : segs)
        for (int n = 0;; ++n)
        {
            const double p = sg.start + n * sg.interval;
            if (p >= sg.end - 1.0) break;
            const double x = (p - start) / (end - start);
            const float g = dbToGain (db0 + (db1 - db0) * x);
            const double ratio = std::pow (2.0, riseSt * x / 12.0);
            const int pos = (int) std::lround (p);
            const int len = std::min ((int) ((hit.size() - 1) / ratio), (int) std::min (sg.interval, end - p));
            for (int i = 0; i < len && pos + i < out.size(); ++i)
            {
                const double sp = i * ratio;
                const int k = (int) sp;
                const float fr = (float) (sp - k);
                float w = g;
                if (i > len - fo) w *= (float) (len - i) / (float) fo;
                for (int c = 0; c < 2; ++c)
                    out.ch[c][(size_t) (pos + i)] += (hit.ch[c][(size_t) k] * (1.0f - fr) + hit.ch[c][(size_t) k + 1] * fr) * w;
            }
        }
}

// places hits at given beat positions in each bar
void renderPattern (Audio& out, const Audio& hit, const std::vector<double>& beatsInBar, int from, int to, double spb, float gain)
{
    if (hit.size() == 0) return;
    const double bar = spb * 4.0;
    for (int b = (int) std::floor (from / bar); b * bar < to; ++b)
        for (double bt : beatsInBar)
        {
            const int pos = (int) std::lround (b * bar + bt * spb);
            if (pos < from || pos >= to) continue;
            for (int i = 0; i < hit.size() && pos + i < out.size(); ++i)
                for (int c = 0; c < 2; ++c) out.ch[c][(size_t) (pos + i)] += hit.ch[c][(size_t) i] * gain;
        }
}

double rms (const Audio& a, int from, int to)
{
    from = std::max (0, from);
    to = std::min (to, a.size());
    if (to <= from) return 0.0;
    double e = 0.0;
    for (int i = from; i < to; ++i) e += 0.5 * ((double) a.ch[0][(size_t) i] * a.ch[0][(size_t) i] + (double) a.ch[1][(size_t) i] * a.ch[1][(size_t) i]);
    return std::sqrt (e / (to - from));
}

// reverb tail of src[from..to) heard from 'to' onwards, matched to that piece's level, fading out by 'until'
void addTail (Audio& out, const Audio& src, int from, int to, int until, double room, double sr, float gain)
{
    from = std::max (0, from);
    to = std::min (to, src.size());
    until = std::min (until, out.size());
    if (to <= from || until <= to) return;
    Reverb rv (sr, room, 0.3);
    Audio wet;
    wet.resize (until - to);
    for (int i = from; i < until; ++i)
    {
        const float l = i < to ? src.ch[0][(size_t) i] : 0.0f, r = i < to ? src.ch[1][(size_t) i] : 0.0f;
        const float yl = rv.tick (0, l), yr = rv.tick (1, r);
        if (i >= to) { wet.ch[0][(size_t) (i - to)] = yl; wet.ch[1][(size_t) (i - to)] = yr; }
    }
    const double srcR = rms (src, from, to), wetR = rms (wet, 0, std::min (wet.size(), (int) (sr * 0.1)));
    if (srcR < 1e-6 || wetR < 1e-9) return;
    const float g = (float) (srcR / wetR) * gain;
    const int n = wet.size();
    for (int i = 0; i < n; ++i)
    {
        const float env = (float) std::pow (1.0 - (double) i / n, 1.5);
        out.ch[0][(size_t) (to + i)] += wet.ch[0][(size_t) i] * g * env;
        out.ch[1][(size_t) (to + i)] += wet.ch[1][(size_t) i] * g * env;
    }
}

void safety (Audio& a, float ceiling = 0.98f)
{
    for (auto& c : a.ch)
        for (auto& x : c)
            if (! std::isfinite (x)) x = 0.0f;
    const float pk = a.peak();
    if (pk > ceiling)
        for (auto& c : a.ch)
            for (auto& x : c) x *= ceiling / pk;
}
} // namespace

// ---------------------------------------------------------------- public helpers
int snapLoopLength (int size, double sr, double bpm, std::string* info)
{
    const double spb = 60.0 / bpm * sr, bar = spb * 4.0;
    const double bars = size / bar;
    char buf[96];
    if (bars >= 0.75)
    {
        const int n = std::max (1, (int) std::lround (bars));
        if (info != nullptr)
        {
            if (std::abs (bars - n) > 0.1) std::snprintf (buf, sizeof buf, "%.2f bars - check the clip tempo", bars);
            else std::snprintf (buf, sizeof buf, "%d bar%s", n, n == 1 ? "" : "s");
            *info = buf;
        }
        return (int) std::lround (n * bar);
    }
    const int beats = std::max (1, (int) std::lround (size / spb));
    if (info != nullptr)
    {
        std::snprintf (buf, sizeof buf, beats == 1 ? "one hit (repeats every beat)" : "%d beats", beats);
        *info = buf;
    }
    return (int) std::lround (beats * spb);
}

std::string noteName (int midi)
{
    static const char* names[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    return std::string (names[((midi % 12) + 12) % 12]) + std::to_string (midi / 12 - 1);
}

int detectRootPitchClass (const Audio& bass, double sr)
{
    if (bass.size() < (int) (sr * 0.1)) return -1;
    // low-pass and decimate to ~sr/8 so the pitch search is fast
    const int dec = 8;
    const double dsr = sr / dec;
    Biquad f1, f2, f3;
    f1.set (false, 300.0, 0.7071, sr);
    f2.set (false, 300.0, 0.7071, sr);
    f3.set (false, 300.0, 0.7071, sr);
    std::vector<float> x;
    x.reserve ((size_t) (bass.size() / dec + 1));
    for (int i = 0; i < bass.size(); ++i)
    {
        const float y = f3.process (f2.process (f1.process (0.5f * (bass.ch[0][(size_t) i] + bass.ch[1][(size_t) i]))));
        if (i % dec == 0) x.push_back (y);
    }
    const int W = (int) (dsr * 0.12), maxLag = (int) (dsr / 25.0), minLag = (int) (dsr / 250.0), hop = W / 2;
    double hist[12] = {};
    std::vector<double> d ((size_t) maxLag + 2);
    for (int s = 0; s + W + maxLag + 1 < (int) x.size(); s += hop)
    {
        double e = 0.0;
        for (int i = 0; i < W; ++i) e += (double) x[(size_t) (s + i)] * x[(size_t) (s + i)];
        if (e / W < 1e-7) continue;
        // YIN cumulative mean normalised difference
        double run = 0.0;
        d[0] = 1.0;
        int best = -1;
        for (int tau = 1; tau <= maxLag; ++tau)
        {
            double sum = 0.0;
            for (int i = 0; i < W; ++i)
            {
                const double df = x[(size_t) (s + i)] - x[(size_t) (s + i + tau)];
                sum += df * df;
            }
            run += sum;
            d[(size_t) tau] = run > 0 ? sum * tau / run : 1.0;
        }
        for (int tau = minLag; tau < maxLag; ++tau)
            if (d[(size_t) tau] < 0.2 && d[(size_t) tau] <= d[(size_t) tau + 1]) { best = tau; break; }
        if (best < 0) continue;
        // parabolic refinement
        const double a = d[(size_t) best - 1], b = d[(size_t) best], c = d[(size_t) best + 1];
        const double den = a - 2 * b + c;
        const double t = best + (std::abs (den) > 1e-12 ? 0.5 * (a - c) / den : 0.0);
        const double f = dsr / t;
        const int midi = (int) std::lround (69.0 + 12.0 * std::log2 (f / 440.0));
        hist[((midi % 12) + 12) % 12] += std::sqrt (e);
    }
    int pc = -1;
    double bestW = 0.0;
    for (int k = 0; k < 12; ++k)
        if (hist[k] > bestW) { bestW = hist[k]; pc = k; }
    return pc;
}

Structure computeStructure (const Settings& s)
{
    static const int tplBars[3] = { 8, 16, 32 }, tplStrip[3] = { 2, 4, 8 }, tplBuild[3] = { 2, 4, 8 };
    static const int stripOpt[5] = { 0, 1, 2, 4, 8 }, buildOpt[4] = { 0, 2, 4, 8 };
    static const double gapOpt[3] = { 0.0, 0.5, 1.0 };
    const int tp = std::clamp (s.geti ("template"), 0, 2);
    const int L = tplBars[tp];
    int S = stripOpt[std::clamp (s.geti ("strip"), 0, 4)];
    int U = buildOpt[std::clamp (s.geti ("build"), 0, 3)];
    if (S == 0) S = tplStrip[tp];
    if (U == 0) U = tplBuild[tp];
    U = std::min (U, L / 2);
    S = std::max (1, std::min (S, L - U - 1));
    return { L, S, L - S - U, U, gapOpt[std::clamp (s.geti ("gap"), 0, 2)] };
}

// ---------------------------------------------------------------- render
RenderResult render (const RenderInput& in)
{
    RenderResult R;
    R.sr = in.sr;
    R.bpm = in.bpm;
    const auto& s = in.s;
    if (in.sr < 8000.0 || in.bpm < 40.0 || in.bpm > 300.0) { R.error = "Tempo or sample rate out of range"; return R; }

    const double sr = in.sr, spb = 60.0 / in.bpm * sr, bar = spb * 4.0;

    // ---- structure
    const Structure st = computeStructure (s);
    const int L = st.bars, S = st.strip, B = st.breathe, U = st.build;
    const double gapBeats = st.gapBeats;

    R.bars = L; R.stripBars = S; R.breatheBars = B; R.buildBars = U; R.gapBeats = gapBeats;
    const int total = (int) std::lround (L * bar);
    const double stripEnd = S * bar, buildStart = (S + B) * bar, gapStart = total - gapBeats * spb;
    R.total = total;
    R.stripEnd = (int) std::lround (stripEnd);
    R.buildStart = (int) std::lround (buildStart);
    R.gapStart = (int) std::lround (gapStart);

    // ---- strip order: who leaves when (kick, bass, hats)
    static const int orders[4][3] = { { 1, 0, 2 }, { 0, 1, 2 }, { 2, 1, 0 }, { 0, 0, 0 } };   // order[k] = lane leaving k-th
    const int ord = std::clamp (s.geti ("order"), 0, 3);
    std::array<double, 3> leave {};
    for (int k = 0; k < 3; ++k)
    {
        double t = 0.0;
        if (ord != 3) t = S >= 3 ? std::floor (k * S / 3.0) * bar : std::floor (k * S * 4.0 / 3.0) * spb;
        leave[(size_t) orders[ord][k]] = t;
    }
    for (int k = 0; k < 3; ++k) R.leave[(size_t) k] = (int) std::lround (leave[(size_t) k]);

    const double fShort = sr * 0.004;   // click-free switch
    const double fSoft = spb;           // gentle change for music

    // ---- sources, tiled to the full length
    std::array<Audio, kNumSources> loop;
    std::array<bool, kNumSources> has {};
    for (int k = 0; k < kNumSources; ++k)
    {
        if (in.src[(size_t) k] == nullptr || in.src[(size_t) k]->size() < 16) continue;
        has[(size_t) k] = true;
        const int len = snapLoopLength (in.src[(size_t) k]->size(), sr, in.bpm, &R.loopInfo[(size_t) k]);
        loop[(size_t) k] = tile (*in.src[(size_t) k], len, total);
    }

    auto& lanes = R.lanes;
    auto& txt = R.laneText;
    auto choiceTxt = [&] (const char* key) { return s.choiceName (key); };

    // ================================================================ KICK
    if (has[Kick])
    {
        const Audio& K = loop[Kick];
        Audio& out = lanes[Kick];
        out.resize (total);
        const Audio hit = extractHit (*in.src[Kick], sr, spb);
        const double lv = leave[0];
        addWindowed (out, K, 0, 0, lv, fShort, total);
        Audio br;
        br.resize (total);
        switch (s.geti ("kick.breathe"))
        {
            case 1: staticFilter (K, br, true, s.get ("kick.ghosthp"), sr, std::max (0, (int) (lv - sr * 0.05)), (int) buildStart + 4096);
                    for (auto& c : br.ch) for (auto& x : c) x *= dbToGain (s.get ("kick.ghostlevel"));
                    break;
            case 2: renderPattern (br, hit, { 0.0 }, std::max (0, (int) lv - 1), (int) buildStart, spb, dbToGain (-3)); break;
            case 3: renderPattern (br, hit, { 0.0, 2.0 }, std::max (0, (int) lv - 1), (int) buildStart, spb, dbToGain (-3)); break;
            default: break;
        }
        addWindowed (out, br, lv, fShort, buildStart, fShort, total);
        Audio bu;
        bu.resize (total);
        const int kb = s.geti ("kick.build");
        if (kb == 0)
        {
            // roll: 1/4 for the first half, 1/8 for the next quarter, 1/16 to the end
            const double len = gapStart - buildStart;
            auto snapB = [&] (double t) { return buildStart + std::round ((t - buildStart) / spb) * spb; };
            const double b1 = snapB (buildStart + len * 0.5), b2 = snapB (buildStart + len * 0.75);
            renderRoll (bu, hit, { { buildStart, b1, spb }, { b1, b2, spb / 2 }, { b2, gapStart, spb / 4 } },
                        buildStart, gapStart, -10.0, 0.0, s.get ("kick.rise"), sr);
        }
        else if (kb == 1) bu = K;
        addWindowed (out, bu, buildStart, fShort, gapStart, fShort, total);
        txt[Kick] = choiceTxt ("kick.breathe") + " + " + (kb == 2 ? std::string ("no build") : choiceTxt ("kick.build"));
    }

    // ================================================================ BASS
    if (has[Bass])
    {
        const Audio& Bs = loop[Bass];
        Audio& out = lanes[Bass];
        out.resize (total);
        const double lv = leave[1];
        const int mode = s.geti ("bass.out");
        static const double fadeBars[3] = { 0.5, 1.0, 2.0 };
        if (mode == 0)
        {
            // low-pass closes from 18 kHz to 60 Hz, then the bass is gone
            const double fl = std::min (fadeBars[std::clamp (s.geti ("bass.fade"), 0, 2)] * bar, buildStart - lv);
            const double fEnd = lv + std::max (spb, fl);
            Audio sw;
            sw.resize (total);
            sweepFilter (Bs, sw, (int) lv, (int) fEnd + 1, false,
                         [&] (int i) { const double x = std::clamp ((i - lv) / (fEnd - lv), 0.0, 1.0); return 18000.0 * std::pow (60.0 / 18000.0, std::pow (x, 0.6)); }, sr);
            addWindowed (out, Bs, 0, 0, lv, fShort, total);
            addWindowed (out, sw, lv, fShort, fEnd, sr * 0.01, total);
        }
        else
        {
            addWindowed (out, Bs, 0, 0, lv, fShort, total);
            if (mode == 1) addTail (out, Bs, (int) (lv - spb / 2), (int) lv, std::min ((int) buildStart, (int) (lv + spb * 3)), 0.8, sr, 0.7f);
        }
        // drop tease: the bass comes back under a rising low-pass at the end of the build
        static const int teaseBars[3] = { 0, 1, 2 };
        const int tb = std::min (teaseBars[std::clamp (s.geti ("bass.tease"), 0, 2)], U);
        if (tb > 0)
        {
            const double t0 = gapStart - tb * bar + gapBeats * spb;   // starts on a bar line
            const double top = s.get ("bass.teasetop");
            Audio te;
            te.resize (total);
            sweepFilter (Bs, te, (int) t0, (int) gapStart + 1, false,
                         [&] (int i) { const double x = std::clamp ((i - t0) / (gapStart - t0), 0.0, 1.0); return 120.0 * std::pow (top / 120.0, x * x); }, sr);
            for (int i = (int) t0; i < (int) gapStart && i < total; ++i)
            {
                const float g = dbToGain (-15.0 + 11.0 * (i - t0) / (gapStart - t0));
                te.ch[0][(size_t) i] *= g;
                te.ch[1][(size_t) i] *= g;
            }
            addWindowed (out, te, t0, bar / 4, gapStart, fShort, total);
        }
        txt[Bass] = choiceTxt ("bass.out") + (tb > 0 ? " + tease" : "");
    }

    // ================================================================ HATS
    if (has[Hats])
    {
        const Audio& H = loop[Hats];
        Audio& out = lanes[Hats];
        out.resize (total);
        const double lv = leave[2];
        auto thin = [&] (int from, int to)
        {
            // keep only the off-beat 8ths
            Audio t;
            t.resize (total);
            const double slot = spb / 2;
            for (int n = (int) std::floor (from / slot); n * slot < to; ++n)
                if (n % 2 == 1) addWindowed (t, H, n * slot, fShort, (n + 1) * slot, fShort, total);
            return t;
        };
        addWindowed (out, H, 0, 0, lv, fShort, total);
        const int hb = s.geti ("hats.breathe");
        if (hb == 1) addWindowed (out, thin ((int) lv, (int) buildStart), lv, fShort, buildStart, fShort, total);
        else if (hb == 2)
        {
            Audio g;
            g.resize (total);
            staticFilter (H, g, false, 6000.0, sr, std::max (0, (int) (lv - sr * 0.05)), (int) buildStart + 4096);
            addWindowed (out, g, lv, fShort, buildStart, fShort, total, dbToGain (-14));
        }
        const int hu = s.geti ("hats.build");
        if (hu == 0)
        {
            // gradual return: thin then full, rising from -24 dB to 0 dB
            const double mid = buildStart + std::round ((gapStart - buildStart) / 2 / bar) * bar;
            Audio t = thin ((int) buildStart, (int) mid + 1), f = H;
            Audio both;
            both.resize (total);
            addWindowed (both, t, buildStart, fShort, std::max (mid, buildStart + spb), fShort, total);
            addWindowed (both, f, std::max (mid, buildStart + spb), fShort, gapStart, fShort, total);
            for (int i = (int) buildStart; i < (int) gapStart && i < total; ++i)
            {
                const float g = dbToGain (-24.0 + 24.0 * (i - buildStart) / (gapStart - buildStart));
                both.ch[0][(size_t) i] *= g;
                both.ch[1][(size_t) i] *= g;
            }
            addWindowed (out, both, buildStart, fShort, gapStart, fShort, total);
        }
        else if (hu == 1) addWindowed (out, H, buildStart, fShort, gapStart, fShort, total);
        txt[Hats] = choiceTxt ("hats.breathe") + " + " + (hu == 2 ? std::string ("no build") : choiceTxt ("hats.build"));
    }

    // ================================================================ SNARE (leaves with the kick)
    if (has[Snare])
    {
        const Audio& Sn = loop[Snare];
        Audio& out = lanes[Snare];
        out.resize (total);
        const double lv = leave[0];
        addWindowed (out, Sn, 0, 0, lv, fShort, total);
        if (s.geti ("snare.breathe") == 1) addWindowed (out, Sn, lv, fShort, buildStart, fShort, total, dbToGain (-14));
        const int sb = s.geti ("snare.build");
        if (sb == 0)
        {
            const Audio hit = extractHit (*in.src[Snare], sr, spb);
            const double len = gapStart - buildStart;
            auto snapB = [&] (double t) { return buildStart + std::round ((t - buildStart) / spb) * spb; };
            const double q1 = snapB (buildStart + len * 0.25), q2 = snapB (buildStart + len * 0.5), q3 = snapB (buildStart + len * 0.75);
            Audio bu;
            bu.resize (total);
            renderRoll (bu, hit, { { buildStart, q1, spb }, { q1, q2, spb / 2 }, { q2, q3, spb / 4 }, { q3, gapStart, spb / 8 } },
                        buildStart, gapStart, -12.0, 0.0, s.get ("snare.rise"), sr);
            addWindowed (out, bu, buildStart, fShort, gapStart, fShort, total);
        }
        else if (sb == 1)
        {
            Audio bu = Sn;
            for (int i = (int) buildStart; i < (int) gapStart && i < total; ++i)
            {
                const float g = dbToGain (-18.0 + 18.0 * (i - buildStart) / (gapStart - buildStart));
                bu.ch[0][(size_t) i] *= g;
                bu.ch[1][(size_t) i] *= g;
            }
            addWindowed (out, bu, buildStart, fShort, gapStart, fShort, total);
        }
        txt[Snare] = (s.geti ("snare.breathe") == 1 ? std::string ("Ghost") : std::string ("Off")) + " + " + (sb == 2 ? std::string ("no build") : choiceTxt ("snare.build"));
    }

    // ================================================================ MUSIC
    if (has[Music])
    {
        const Audio& M = loop[Music];
        Audio& out = lanes[Music];
        out.resize (total);
        addWindowed (out, M, 0, 0, stripEnd, fSoft, total);
        if (s.geti ("music.breathe") == 1)
        {
            Audio soft;
            soft.resize (total);
            staticFilter (M, soft, false, 2500.0, sr, std::max (0, (int) (stripEnd - fSoft)), (int) (buildStart + fSoft) + 1);
            addWindowed (out, soft, stripEnd, fSoft, buildStart, fSoft, total);
        }
        else addWindowed (out, M, stripEnd, fSoft, buildStart, fSoft, total);
        if (s.geti ("music.sweep") == 1)
        {
            const double to = s.get ("music.sweepto");
            Audio hp;
            hp.resize (total);
            sweepFilter (M, hp, std::max (0, (int) (buildStart - fSoft)), (int) gapStart + 1, true,
                         [&] (int i) { const double x = std::clamp ((i - buildStart) / (gapStart - buildStart), 0.0, 1.0); return 20.0 * std::pow (to / 20.0, std::pow (x, 1.5)); }, sr);
            addWindowed (out, hp, buildStart, fSoft, gapStart, fShort, total);
        }
        else addWindowed (out, M, buildStart, fSoft, gapStart, fShort, total);
        const bool thr = s.geti ("music.throw") == 1 && gapBeats > 0.0;
        if (thr) addTail (out, out, (int) (gapStart - spb), (int) gapStart, total, 0.88, sr, 0.8f);
        txt[Music] = std::string (s.geti ("music.breathe") == 1 ? "Soft" : "Full") + (s.geti ("music.sweep") == 1 ? " + HP sweep" : "") + (thr ? " + throw" : "");
    }

    // ================================================================ WASH PAD (from Music)
    if (has[Music] && s.geti ("pad.on") == 1)
    {
        const Audio& M = loop[Music];
        Audio lp;
        lp.resize (total);
        staticFilter (M, lp, false, s.get ("pad.tone"), sr);
        Reverb rv (sr, 0.70 + 0.30 * (s.get ("pad.size") - 50.0) / 50.0, 0.45);
        Audio& out = lanes[Pad];
        out.resize (total);
        for (int i = 0; i < total; ++i)
        {
            out.ch[0][(size_t) i] = rv.tick (0, lp.ch[0][(size_t) i]);
            out.ch[1][(size_t) i] = rv.tick (1, lp.ch[1][(size_t) i]);
        }
        // level: relative to the music during the breathe section
        const double mR = rms (M, (int) stripEnd, (int) buildStart), pR = rms (out, (int) stripEnd, (int) buildStart);
        float g = pR > 1e-9 ? (float) (mR / pR) * dbToGain (s.get ("pad.level")) : 0.0f;
        const int pb = s.geti ("pad.build");
        for (int i = 0; i < total; ++i)
        {
            double env;
            if (i < stripEnd) env = smooth ((double) i / stripEnd);                      // fades in through the strip
            else if (i < buildStart) env = 1.0;
            else
            {
                const double x = (i - buildStart) / std::max (1.0, gapStart - buildStart);
                env = pb == 0 ? std::pow (10.0, 4.0 * x / 20.0) : pb == 1 ? 1.0 : 1.0 - smooth (x);
            }
            const float w = g * (float) env;
            out.ch[0][(size_t) i] *= w;
            out.ch[1][(size_t) i] *= w;
        }
        // stop at the gap
        Audio cut;
        cut.resize (total);
        addWindowed (cut, out, 0, 0, gapStart - sr * 0.006, sr * 0.01, total);   // fully silent by the gap
        out = std::move (cut);
        safety (out, 0.9f);
        txt[Pad] = "From Music, " + choiceTxt ("pad.build");
    }
    else if (s.geti ("pad.on") == 1) txt[Pad] = "Needs a Music clip";
    else txt[Pad] = "Off";

    // ================================================================ SUB DRONE (from Bass)
    {
        const int manual = s.geti ("sub.note");   // 0 = Auto, 1..12 = C..B
        int pc = -1;
        R.subAuto = manual == 0;
        if (manual > 0) pc = manual - 1;
        else if (has[Bass]) pc = detectRootPitchClass (*in.src[Bass], sr);
        if (s.geti ("sub.on") == 1 && pc >= 0)
        {
            const int midi = 24 + pc;   // C1..B1, 33-62 Hz
            R.subNote = noteName (midi);
            const double f = 440.0 * std::pow (2.0, (midi - 69) / 12.0);
            const float ref = has[Bass] ? std::max (0.2f, in.src[Bass]->peak()) : 0.7f;
            const float amp = ref * dbToGain (s.get ("sub.level"));
            const double start = has[Bass] ? leave[1] : 0.0;
            const int sbm = s.geti ("sub.build");
            const double stop = sbm == 2 ? buildStart : gapStart;
            Audio& out = lanes[Sub];
            out.resize (total);
            const double sat = 1.3, norm = std::tanh (sat);
            for (int i = (int) start; i < (int) stop && i < total; ++i)
            {
                double env = smooth ((i - start) / bar);   // 1 bar fade in
                if (i >= buildStart)
                {
                    const double x = (i - buildStart) / std::max (1.0, gapStart - buildStart);
                    if (sbm == 0) env *= 1.0 - x;
                }
                if (sbm == 2 && i > stop - spb) env *= (stop - i) / spb;
                if (i > stop - sr * 0.01) env *= (stop - i) / (sr * 0.01);
                const double y = std::tanh (sat * std::sin (2.0 * kPi * f * i / sr)) / norm;
                out.ch[0][(size_t) i] = out.ch[1][(size_t) i] = (float) (y * amp * env);
            }
            txt[Sub] = R.subNote + (manual == 0 ? " (found in Bass)" : " (picked)") + ", " + choiceTxt ("sub.build");
        }
        else if (s.geti ("sub.on") == 1) txt[Sub] = has[Bass] ? "No clear note in the Bass - pick one" : "Needs a Bass clip or a picked note";
        else txt[Sub] = "Off";
    }

    // ---- finish: safety, activity, mix, energy
    for (int k = 0; k < kNumLanes; ++k)
    {
        R.active[(size_t) k] = lanes[(size_t) k].size() == total && total > 0;
        if (R.active[(size_t) k]) safety (lanes[(size_t) k], 0.999f);
        else if (k < kNumSources) txt[(size_t) k] = "";
    }
    R.mix.resize (total);
    for (int k = 0; k < kNumLanes; ++k)
        if (R.active[(size_t) k])
            for (int c = 0; c < 2; ++c)
                for (int i = 0; i < total; ++i) R.mix.ch[c][(size_t) i] += lanes[(size_t) k].ch[c][(size_t) i];
    safety (R.mix, 0.98f);

    const int beats = (int) std::lround (total / spb);
    R.energy.assign ((size_t) beats, 0.0f);
    double mx = 1e-9;
    std::vector<double> e ((size_t) beats);
    for (int b = 0; b < beats; ++b)
    {
        e[(size_t) b] = rms (R.mix, (int) (b * spb), (int) ((b + 1) * spb));
        mx = std::max (mx, e[(size_t) b]);
    }
    for (int b = 0; b < beats; ++b)
    {
        const double db = 20.0 * std::log10 (e[(size_t) b] / mx + 1e-9);
        R.energy[(size_t) b] = (float) std::clamp (1.0 + db / 24.0, 0.0, 1.0);
    }
    R.ok = true;
    return R;
}
} // namespace bdm
