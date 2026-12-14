// Breakdown Mute (WOLLER) - offline breakdown renderer (plain C++, no JUCE, so it can be tested on its own).
#pragma once
#include "Params.h"
#include <array>
#include <string>
#include <vector>

namespace bdm
{
struct Audio
{
    std::vector<float> ch[2];
    int size() const { return (int) ch[0].size(); }
    void resize (int n) { ch[0].assign ((size_t) std::max (0, n), 0.0f); ch[1].assign ((size_t) std::max (0, n), 0.0f); }
    float peak() const
    {
        float p = 0.0f;
        for (auto& c : ch)
            for (float x : c) p = std::max (p, std::abs (x));
        return p;
    }
};

struct RenderInput
{
    double sr = 48000.0, bpm = 120.0;
    std::array<const Audio*, kNumSources> src {};   // null or empty = no clip in that lane
    Settings s = Settings::defaults();
};

struct RenderResult
{
    bool ok = false;
    std::string error;
    double sr = 48000.0, bpm = 120.0;
    int total = 0;                          // samples
    int bars = 16, stripBars = 4, breatheBars = 8, buildBars = 4;
    double gapBeats = 0.5;
    int stripEnd = 0, buildStart = 0, gapStart = 0;   // samples
    std::array<int, 3> leave {};            // when kick, bass, hats drop out (samples)

    std::array<Audio, kNumLanes> lanes;     // each the full breakdown length, starting at bar 1
    std::array<bool, kNumLanes> active {};
    std::array<std::string, kNumLanes> laneText;   // short summary for the lane row
    std::array<std::string, kNumSources> loopInfo; // e.g. "2 bars"
    Audio mix;                              // preview mix of all active lanes
    std::vector<float> energy;              // 0..1, one value per beat
    std::string subNote;                    // e.g. "F#1"
    bool subAuto = true;
};

struct Structure { int bars, strip, breathe, build; double gapBeats; };
Structure computeStructure (const Settings&);   // the section lengths these settings give

RenderResult render (const RenderInput&);

// helpers exposed for the tests
int snapLoopLength (int size, double sr, double bpm, std::string* info);
int detectRootPitchClass (const Audio& bass, double sr);    // 0 = C ... 11 = B, -1 if none found
std::string noteName (int midi);
} // namespace bdm
