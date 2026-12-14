// BrkTest: drives the real plugin processor + editor without a DAW.
// Usage: HOME=<scratch> BrkTest <outFolder>   (it writes into ~/Music)
#include <JuceHeader.h>
#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "../Tools/TestKit.h"

static int fails = 0, checks = 0;
static void check (bool ok, const juce::String& what)
{
    ++checks;
    std::cout << (ok ? "  ok    " : "  FAIL  ") << what << std::endl;
    if (! ok) ++fails;
}

struct FakeHost : juce::AudioPlayHead
{
    double bpm = 150.0;
    juce::Optional<PositionInfo> getPosition() const override
    {
        PositionInfo p;
        p.setBpm (bpm);
        return p;
    }
};

static void pump (int ms) { juce::MessageManager::getInstance()->runDispatchLoopUntil (ms); }

static void settle (BrkProcessor& p)
{
    for (int i = 0; i < 600; ++i)
    {
        pump (10);
        if (! p.isRendering() && (! p.isGenerated() || p.hasResult())) { pump (20); if (! p.isRendering()) return; }
    }
}

static void writeWav (const juce::File& f, const bdm::Audio& a, double sr)
{
    f.deleteFile();
    juce::WavAudioFormat wav;
    auto* os = f.createOutputStream().release();
    std::unique_ptr<juce::AudioFormatWriter> w (wav.createWriterFor (os, sr, 2, 24, {}, 0));
    const float* ch[2] = { a.ch[0].data(), a.ch[1].data() };
    w->writeFromFloatArrays (ch, 2, a.size());
}

static int wavLength (const juce::File& f)
{
    juce::AudioFormatManager fm;
    fm.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> r (fm.createReaderFor (f));
    return r != nullptr ? (int) r->lengthInSamples : -1;
}

static void snapshot (juce::Component& c, const juce::File& f)
{
    auto img = c.createComponentSnapshot (c.getLocalBounds(), true, 1.0f);
    f.deleteFile();
    juce::FileOutputStream os (f);
    juce::PNGImageFormat().writeImageToStream (img, os);
}

static void play (BrkProcessor& p, juce::AudioBuffer<float>& b, juce::MidiBuffer& m)
{
    b.clear();
    p.processBlock (b, m);
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    const juce::File outDir (argc > 1 ? juce::File::getCurrentWorkingDirectory().getChildFile (argv[1]) : juce::File::getCurrentWorkingDirectory());
    outDir.createDirectory();
    const double sr = 48000.0;
    FakeHost host;
    juce::MidiBuffer midi;
    juce::AudioBuffer<float> buf (2, 512);

    // test loops as real WAV files
    auto inDir = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("brk_in");
    inDir.deleteRecursively();
    inDir.createDirectory();
    auto kit = testkit::makeKit (44100.0, 150.0);   // files at 44.1 kHz, plugin at 48 kHz: checks resampling
    const juce::File files[5] = { inDir.getChildFile ("Kick Loop.wav"), inDir.getChildFile ("Bass F#.wav"), inDir.getChildFile ("Hats.wav"), inDir.getChildFile ("Clap.wav"), inDir.getChildFile ("Chords.wav") };
    const bdm::Audio* src[5] = { &kit.kick, &kit.bass, &kit.hats, &kit.snare, &kit.music };
    for (int k = 0; k < 5; ++k) writeWav (files[k], *src[k], 44100.0);
    juce::File (juce::File::getSpecialLocation (juce::File::userMusicDirectory).getChildFile ("Ableton").getChildFile ("User Library")).createDirectory();

    BrkProcessor p;
    p.setPlayConfigDetails (2, 2, sr, 512);
    p.prepareToPlay (sr, 512);
    p.setPlayHead (&host);
    play (p, buf, midi);
    pump (100);

    std::cout << "Loading" << std::endl;
    check (BrkProcessor::version() == "1.0.0", "version " + BrkProcessor::version());
    check (p.getBpm() == 150.0 && p.isBpmFromHost(), "tempo read from the host");
    for (int k = 0; k < 5; ++k)
    {
        juce::String err;
        check (p.loadFile (k, files[k], err) && p.hasClip (k), "load " + files[k].getFileName() + " " + err);
    }
    {
        juce::String err;
        auto bad = inDir.getChildFile ("notes.txt");
        bad.replaceWithText ("hello");
        check (! p.loadFile (0, bad, err) && err.isNotEmpty() && p.hasClip (0), "bad file refused, kick kept: " + err);
        check (! p.loadFile (bdm::Pad, files[4], err), "can't drop into Wash Pad");
    }
    settle (p);
    check (! p.hasResult() && ! p.isGenerated(), "nothing renders before GENERATE");

    std::cout << "Generate" << std::endl;
    p.generate();
    settle (p);
    auto r = p.getResult();
    const double spb = 60.0 / 150.0 * sr;
    check (r != nullptr && r->ok && r->bars == 16 && std::abs (r->total - 64 * spb) < 2, "16 bars at 150 BPM");
    bool allActive = true;
    for (int k = 0; k < bdm::kNumLanes; ++k) allActive = allActive && r->active[(size_t) k];
    check (allActive, "all 7 lanes made");
    check (r->subNote == "F#1", "sub drone found " + juce::String (r->subNote));
    check (r->loopInfo[0] == "1 bar" && r->loopInfo[4] == "4 bars", "loop lengths after resampling: " + juce::String (r->loopInfo[0]) + ", " + juce::String (r->loopInfo[4]));

    p.setSetting ("template", 0);
    settle (p);
    check (p.getResult()->bars == 8, "changing a setting re-renders by itself");
    p.setSetting ("template", 1);
    host.bpm = 128.0;
    play (p, buf, midi);
    pump (200);
    settle (p);
    check (std::abs (p.getResult()->bpm - 128.0) < 1e-6 && std::abs (p.getResult()->total - 64 * 60.0 / 128.0 * sr) < 2, "tempo change re-renders at 128 BPM");
    host.bpm = 150.0;
    play (p, buf, midi);
    pump (200);
    settle (p);

    std::cout << "Preview" << std::endl;
    {
        r = p.getResult();
        p.setPreviewing (true);
        play (p, buf, midi);
        float pk = 0;
        for (int i = 0; i < 512; ++i) pk = juce::jmax (pk, std::abs (buf.getSample (0, i)));
        check (p.isPreviewing() && pk > 0.01f, "preview plays the mix");
        int guard = 0;
        while (p.isPreviewing() && guard++ < 100000) play (p, buf, midi);
        check (! p.isPreviewing(), "preview stops at the end");
        // solo the kick: output matches the kick lane exactly
        p.setSolo (bdm::Kick);
        p.setPreviewing (true);
        play (p, buf, midi);
        float d = 0;
        for (int i = 0; i < 512; ++i) d = juce::jmax (d, std::abs (buf.getSample (0, i) - r->lanes[bdm::Kick].ch[0][(size_t) i]));
        check (p.getSolo() == bdm::Kick && d < 1e-6f, "solo plays just the kick lane");
        p.setSolo (bdm::Kick);
        check (p.getSolo() == -1, "clicking solo again goes back to the mix");
        p.setLooping (true);
        guard = 0;
        int played = 512;
        while (played < r->total + 4096 && guard++ < 100000) { play (p, buf, midi); played += 512; }
        check (p.isPreviewing() && p.getPlayPosition() == played % r->total, "LOOP wraps around");
        for (int k = 0; k < 10; ++k) play (p, buf, midi);
        const int before = p.getPlayPosition();
        p.setSetting ("gap", 2);
        settle (p);
        play (p, buf, midi);
        check (p.isPreviewing() && p.getPlayPosition() == (before + 512) % p.getResult()->total, "live change while looping keeps its place");
        p.setLooping (false);
        p.setPreviewing (false);
        p.setSetting ("gap", 1);
        settle (p);
    }

    std::cout << "Files" << std::endl;
    {
        auto f1 = p.writeLaneForDrag (bdm::Kick), f2 = p.writeLaneForDrag (bdm::Kick);
        check (f1.existsAsFile() && f2.existsAsFile() && f1 != f2, "drag files never overwrite: " + f1.getFileName() + ", " + f2.getFileName());
        check (wavLength (f1) == p.getResult()->total, "dragged clip is the full breakdown length");
        auto fs = p.writeLaneForDrag (bdm::Sub);
        check (fs.getFileName().contains ("SubDrone-Fs1") && ! fs.getFileName().contains ("#"), "sub file name: " + fs.getFileName());
        juce::String where;
        auto dir = p.saveAll (where);
        auto wavs = dir.findChildFiles (juce::File::findFiles, false, "*.wav");
        check (dir.isDirectory() && dir.getFullPathName().contains ("User Library/Samples/Breakdown Mute") && wavs.size() == 7, "SAVE ALL: 7 clips in " + where);
        bool sameLen = true;
        for (auto& w : wavs) sameLen = sameLen && wavLength (w) == p.getResult()->total;
        check (sameLen, "every saved clip has the same length (they line up)");
        auto dir2 = p.saveAll (where);
        check (dir2.isDirectory() && dir2 != dir, "a second SAVE ALL makes a new folder");
    }

    std::cout << "Recipes and Reset All" << std::endl;
    {
        p.setSetting ("kick.breathe", 3);
        p.setSetting ("pad.level", -4);
        check (p.saveRecipe ("My Break"), "save recipe");
        check (! p.saveRecipe ("Hard Cut"), "can't overwrite a built-in recipe");
        check (p.getRecipeNames().contains ("My Break") && p.getRecipeNames()[0] == "Standard", "recipe list");
        p.resetAll();
        check (p.getSetting ("kick.breathe") == 1 && p.getSetting ("pad.level") == -8, "Reset All restores defaults");
        bool clips = true;
        for (int k = 0; k < 5; ++k) clips = clips && p.hasClip (k);
        check (clips, "Reset All keeps the clips");
        check (p.loadRecipe ("My Break") && p.getSetting ("kick.breathe") == 3 && p.getSetting ("pad.level") == -4, "load my recipe");
        check (p.loadRecipe ("Hard Cut") && p.getSetting ("order") == 3 && p.getSetting ("gap") == 2 && p.getSetting ("kick.breathe") == 0, "built-in Hard Cut");
        settle (p);
        r = p.getResult();
        check (r->leave[0] == 0 && r->leave[1] == 0 && r->gapBeats == 1.0, "Hard Cut: everything out at once, 1-beat gap");
        for (auto n : { "Standard", "Quick Reset", "Long Emotional", "Half-time" })
        {
            p.loadRecipe (n);
            settle (p);
            check (p.hasResult() && p.getResult()->ok, juce::String ("recipe renders: ") + n);
        }
        p.loadRecipe ("Standard");
        settle (p);
    }

    std::cout << "Ableton set save / reopen" << std::endl;
    {
        p.setSetting ("music.breathe", 1);
        p.selectedLane = bdm::Music;
        settle (p);
        juce::MemoryBlock st;
        p.getStateInformation (st);
        std::cout << "  state size " << st.getSize() / 1024 << " KB" << std::endl;
        inDir.deleteRecursively();   // the clips must come back even if the files are gone
        BrkProcessor p2;
        p2.setPlayConfigDetails (2, 2, sr, 512);
        p2.prepareToPlay (sr, 512);
        p2.setPlayHead (&host);
        play (p2, buf, midi);
        p2.setStateInformation (st.getData(), (int) st.getSize());
        settle (p2);
        bool clips = true;
        for (int k = 0; k < 5; ++k) clips = clips && p2.hasClip (k) && p2.getClipName (k) == p.getClipName (k);
        check (clips, "clips restored from the set (original files deleted)");
        check (p2.getSetting ("music.breathe") == 1 && p2.selectedLane == bdm::Music, "settings restored");
        check (p2.hasResult() && p2.getResult()->total == p.getResult()->total, "breakdown re-rendered after reopening");
        double diff = 0;
        for (int i = 0; i < p.getResult()->total; i += 97) diff = juce::jmax (diff, (double) std::abs (p.getResult()->lanes[bdm::Music].ch[0][(size_t) i] - p2.getResult()->lanes[bdm::Music].ch[0][(size_t) i]));
        check (diff < 1e-4, "same audio after reopening (" + juce::String (diff) + ")");
        // sample rate change
        p2.prepareToPlay (44100.0, 512);
        settle (p2);
        check (p2.getResult()->sr == 44100.0 && std::abs (p2.getResult()->total - 64 * 60.0 / 150.0 * 44100.0) < 2, "sample rate change re-renders at 44.1 kHz");
        p2.clearLane (bdm::Bass);
        settle (p2);
        check (! p2.getResult()->active[bdm::Bass] && ! p2.getResult()->active[bdm::Sub], "clearing Bass removes Bass and its Sub Drone");
    }

    std::cout << "Editor" << std::endl;
    {
        std::unique_ptr<juce::AudioProcessorEditor> ed (p.createEditor());
        ed->setVisible (true);
        pump (100);
        check (ed->getWidth() == 1000 && ed->getHeight() == 790, "editor size");
        auto* be = dynamic_cast<BrkEditor*> (ed.get());
        be->selectLane (bdm::Kick);
        p.setLooping (true);
        p.setPreviewing (true);
        for (int k = 0; k < 900; ++k) play (p, buf, midi);
        pump (100);
        be->setStatus ("Saved to User Library > Samples > Breakdown Mute > Chords BD 16bars (7 clips)");
        snapshot (*ed, outDir.getChildFile ("screenshot.png"));
        be->selectLane (bdm::Music);
        pump (50);
        snapshot (*ed, outDir.getChildFile ("screenshot_music.png"));
        be->selectLane (bdm::Sub);
        pump (50);
        snapshot (*ed, outDir.getChildFile ("screenshot_sub.png"));
        p.setPreviewing (false);
        p.setLooping (false);
        // empty plugin
        BrkProcessor p3;
        p3.setPlayConfigDetails (2, 2, sr, 512);
        p3.prepareToPlay (sr, 512);
        std::unique_ptr<juce::AudioProcessorEditor> ed3 (p3.createEditor());
        ed3->setVisible (true);
        pump (100);
        snapshot (*ed3, outDir.getChildFile ("screenshot_empty.png"));
        check (outDir.getChildFile ("screenshot.png").getSize() > 10000, "screenshots written");
    }

    std::cout << checks << " checks, " << (fails == 0 ? juce::String ("ALL PASSED") : juce::String (fails) + " FAILED") << std::endl;
    return fails == 0 ? 0 : 1;
}
