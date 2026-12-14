// Breakdown Mute (WOLLER) - the settings table shared by the engine, the UI and recipes.
#pragma once
#include <algorithm>
#include <cmath>
#include <map>
#include <string>
#include <vector>

namespace bdm
{
enum class ParamType { Knob, Choice };

struct ParamDef
{
    std::string key;     // e.g. "kick.breathe"
    std::string label;   // shown above the control
    ParamType type;
    double minV, maxV, def;
    std::vector<std::string> choices;   // Choice: value = index
    std::string suffix;                 // Knob: e.g. " dB"
};

inline ParamDef choice (std::string k, std::string l, std::vector<std::string> c, int def)
{
    return { std::move (k), std::move (l), ParamType::Choice, 0.0, (double) c.size() - 1, (double) def, std::move (c), {} };
}
inline ParamDef knob (std::string k, std::string l, double lo, double hi, double def, std::string suffix)
{
    return { std::move (k), std::move (l), ParamType::Knob, lo, hi, def, {}, std::move (suffix) };
}

enum Lane { Kick = 0, Bass, Hats, Snare, Music, Pad, Sub, kNumLanes };
constexpr int kNumSources = 5;   // Kick..Music take a dropped clip; Pad and Sub are made from them

struct LaneDef
{
    std::string id, name, hint;
    std::vector<ParamDef> params;
};

inline const std::vector<ParamDef>& globalParams()
{
    static const std::vector<ParamDef> g {
        choice ("template", "Template", { "Short 8", "Standard 16", "Long 32" }, 1),
        choice ("strip", "Strip", { "Auto", "1 bar", "2 bars", "4 bars", "8 bars" }, 0),
        choice ("build", "Build", { "Auto", "2 bars", "4 bars", "8 bars" }, 0),
        choice ("gap", "Gap", { "Off", "1/2 beat", "1 beat" }, 1),
        choice ("order", "Strip order", { "Bass > Kick > Hats", "Kick > Bass > Hats", "Hats > Bass > Kick", "All at once" }, 0),
    };
    return g;
}

inline const std::vector<LaneDef>& lanes()
{
    static const std::vector<LaneDef> l {
        { "kick", "KICK", "Drop a kick loop (or a single kick hit)",
          { choice ("kick.breathe", "Breathe", { "Mute", "Ghost", "Beat 1 only", "Half-time" }, 1),
            knob ("kick.ghostlevel", "Ghost Level", -30, 0, -14, " dB"),
            knob ("kick.ghosthp", "Ghost Cut", 80, 800, 250, " Hz"),
            choice ("kick.build", "Build", { "Roll", "Full loop", "Off" }, 0),
            knob ("kick.rise", "Roll Rise", 0, 12, 0, " st") } },
        { "bass", "BASS", "Drop a bass loop",
          { choice ("bass.out", "Drop Out", { "Filter out", "Cut + tail", "Cut" }, 0),
            choice ("bass.fade", "Filter Time", { "1/2 bar", "1 bar", "2 bars" }, 1),
            choice ("bass.tease", "Drop Tease", { "Off", "Last bar", "Last 2 bars" }, 2),
            knob ("bass.teasetop", "Tease Opens To", 200, 3000, 1200, " Hz") } },
        { "hats", "HATS", "Drop a hats / percussion loop",
          { choice ("hats.breathe", "Breathe", { "Mute", "Thin", "Ghost" }, 1),
            choice ("hats.build", "Build", { "Gradual return", "Full", "Off" }, 0) } },
        { "snare", "SNARE", "Drop a snare / clap loop (or a single hit)",
          { choice ("snare.breathe", "Breathe", { "Off", "Ghost" }, 0),
            choice ("snare.build", "Build", { "Roll", "Loop return", "Off" }, 0),
            knob ("snare.rise", "Roll Rise", 0, 12, 5, " st") } },
        { "music", "MUSIC", "Drop the music loop (chords, lead, synths)",
          { choice ("music.breathe", "Breathe", { "Full", "Soft" }, 0),
            choice ("music.sweep", "HP Sweep", { "Off", "On" }, 1),
            knob ("music.sweepto", "Sweep To", 200, 4000, 1500, " Hz"),
            choice ("music.throw", "Gap Throw", { "Off", "On" }, 1) } },
        { "pad", "WASH PAD", "Made from your Music clip",
          { choice ("pad.on", "Wash Pad", { "Off", "On" }, 1),
            knob ("pad.level", "Level", -30, 0, -8, " dB"),
            knob ("pad.size", "Size", 50, 100, 90, " %"),
            knob ("pad.tone", "Tone", 500, 8000, 3000, " Hz"),
            choice ("pad.build", "Build", { "Swell", "Hold", "Fade" }, 0) } },
        { "sub", "SUB DRONE", "Made from your Bass clip",
          { choice ("sub.on", "Sub Drone", { "Off", "On" }, 1),
            choice ("sub.note", "Note", { "Auto", "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" }, 0),
            knob ("sub.level", "Level", -30, 0, -12, " dB"),
            choice ("sub.build", "Build", { "Fade out", "Hold", "Cut" }, 0) } },
    };
    return l;
}

inline const std::vector<ParamDef>& allParams()
{
    static const std::vector<ParamDef> all = []
    {
        std::vector<ParamDef> v = globalParams();
        for (auto& ln : lanes())
            v.insert (v.end(), ln.params.begin(), ln.params.end());
        return v;
    }();
    return all;
}

inline const ParamDef* findParam (const std::string& key)
{
    for (auto& p : allParams())
        if (p.key == key) return &p;
    return nullptr;
}

class Settings
{
public:
    static Settings defaults()
    {
        Settings s;
        for (auto& p : allParams()) s.values[p.key] = p.def;
        return s;
    }
    double get (const std::string& k) const
    {
        auto it = values.find (k);
        if (it != values.end()) return it->second;
        auto* p = findParam (k);
        return p != nullptr ? p->def : 0.0;
    }
    int geti (const std::string& k) const { return (int) std::lround (get (k)); }
    void set (const std::string& k, double v)
    {
        if (auto* p = findParam (k)) v = std::clamp (v, p->minV, p->maxV);
        values[k] = v;
    }
    std::string choiceName (const std::string& k) const
    {
        auto* p = findParam (k);
        if (p == nullptr || p->choices.empty()) return {};
        return p->choices[(size_t) std::clamp (geti (k), 0, (int) p->choices.size() - 1)];
    }
    std::map<std::string, double> values;
};
} // namespace bdm
