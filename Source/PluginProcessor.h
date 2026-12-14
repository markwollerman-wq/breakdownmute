// Breakdown Mute (WOLLER) - plugin processor: holds the dropped clips, the settings and the rendered breakdown.
#pragma once
#include <JuceHeader.h>
#include "BreakdownEngine.h"

class BrkProcessor : public juce::AudioProcessor,
                     public juce::ChangeBroadcaster,
                     private juce::Timer
{
public:
    BrkProcessor();
    ~BrkProcessor() override;

    // ---- AudioProcessor
    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "Breakdown Mute"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    static juce::String version() { return JucePlugin_VersionString; }

    // ---- settings
    double getSetting (const std::string& key) const;
    void setSetting (const std::string& key, double v);
    bdm::Settings currentSettings() const;
    void applySettings (const bdm::Settings&);
    void resetAll();                                   // settings back to default, clips stay loaded

    // ---- clips (lanes 0..4)
    bool loadFile (int lane, const juce::File&, juce::String& error);
    void clearLane (int lane);
    bool hasClip (int lane) const;
    juce::String getClipName (int lane) const;
    std::shared_ptr<const bdm::Audio> getClip (int lane) const;

    // ---- rendering
    void generate();                                   // first press turns on live updates
    bool isGenerated() const { return generated; }
    bool isRendering() const { return renderBusy.load() || renderPending.load(); }
    std::shared_ptr<const bdm::RenderResult> getResult() const;
    bool hasResult() const;
    double getBpm() const { return hostBpm.load(); }
    bool isBpmFromHost() const { return bpmFromHost.load(); }
    double getRenderSampleRate() const { return renderSr; }

    // ---- preview
    void setPreviewing (bool on);
    bool isPreviewing() const { return previewing.load(); }
    void setLooping (bool on) { looping = on; sendChangeMessage(); }
    bool isLooping() const { return looping.load(); }
    void setSolo (int lane);                           // -1 = full mix
    int getSolo() const { return solo.load(); }
    int getPlayPosition() const { return playPos.load(); }

    // ---- files
    juce::String laneFileName (int lane) const;
    juce::File writeLaneForDrag (int lane);            // permanent file Ableton can keep referencing
    juce::File saveAll (juce::String& whereText);      // every active lane into one folder
    static juce::File woller();                        // ~/Music/WOLLER/Breakdown Mute

    // ---- recipes
    juce::StringArray getRecipeNames() const;          // built-ins first, then yours
    bool isBuiltInRecipe (const juce::String&) const;
    bool saveRecipe (const juce::String& name);
    bool loadRecipe (const juce::String& name);
    juce::String getCurrentRecipe() const { return currentRecipe; }

    int selectedLane = 0;                              // UI state, remembered with the set

private:
    void timerCallback() override;
    void requestRender();
    void renderLoop();
    void publish (std::shared_ptr<const bdm::RenderResult>);
    void resampleClip (int lane);
    static juce::Identifier idFor (const std::string& key);
    static bool writeWav (const juce::File&, const bdm::Audio&, double sr);
    std::map<std::string, double> builtInRecipe (const juce::String&) const;

    juce::ValueTree settings { "Settings" };
    juce::String currentRecipe { "Standard" };

    // clips: the original file audio, and a copy at the render sample rate
    struct Clip
    {
        juce::AudioBuffer<float> orig;
        double origSr = 0.0;
        juce::String name, path;
        std::shared_ptr<const bdm::Audio> audio;
    };
    std::array<Clip, bdm::kNumSources> clips;
    mutable juce::CriticalSection clipLock;

    double renderSr = 48000.0;
    std::atomic<double> hostBpm { 120.0 };
    std::atomic<bool> bpmFromHost { false }, bpmChanged { false };
    bool generated = false;

    // background render
    struct Job { bdm::Settings s; double sr, bpm; std::array<std::shared_ptr<const bdm::Audio>, bdm::kNumSources> src; };
    std::unique_ptr<Job> pendingJob;
    juce::CriticalSection jobLock;
    std::atomic<bool> renderPending { false }, renderBusy { false }, quit { false };
    juce::WaitableEvent wake;
    std::thread renderThread;

    std::shared_ptr<const bdm::RenderResult> result;
    mutable juce::SpinLock resultLock;

    // preview playback
    std::shared_ptr<const bdm::RenderResult> playing, playingOld;
    juce::SpinLock playLock;
    std::atomic<bool> previewing { false }, looping { false };
    std::atomic<int> playPos { 0 }, solo { -1 }, xfadeLeft { 0 };
    int xfadeLen = 512;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (BrkProcessor)
};
