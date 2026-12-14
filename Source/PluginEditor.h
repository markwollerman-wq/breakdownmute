// Breakdown Mute (WOLLER) - editor: black and neon red, like the rest of the WOLLER family.
#pragma once
#include <JuceHeader.h>
#include "PluginProcessor.h"

namespace woller
{
const juce::Colour bg { 0xff0a0a0c }, panel { 0xff141418 }, panel2 { 0xff1b1b21 }, line { 0xff2a2a32 };
const juce::Colour red { 0xffff1f3d }, redDim { 0xff7a1020 }, text { 0xfff2f2f4 }, grey { 0xff8a8a94 };

class Look : public juce::LookAndFeel_V4
{
public:
    Look();
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool over, bool down) override;
    void drawButtonText (juce::Graphics&, juce::TextButton&, bool over, bool down) override;
    void drawComboBox (juce::Graphics&, int w, int h, bool down, int, int, int, int, juce::ComboBox&) override;
    void positionComboBoxText (juce::ComboBox&, juce::Label&) override;
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos, float a0, float a1, juce::Slider&) override;
    juce::Font getComboBoxFont (juce::ComboBox&) override { return juce::Font (juce::FontOptions (13.0f)); }
    juce::Font getTextButtonFont (juce::TextButton&, int h) override { return juce::Font (juce::FontOptions (juce::jmin (14.0f, (float) h * 0.45f), juce::Font::bold)); }
    void drawPopupMenuBackground (juce::Graphics&, int w, int h) override;
};

void shinyPanel (juce::Graphics&, juce::Rectangle<float>, float corner = 6.0f);
} // namespace woller

class BrkEditor;

class TimelineView : public juce::Component
{
public:
    explicit TimelineView (BrkProcessor& p) : proc (p) {}
    void paint (juce::Graphics&) override;
private:
    BrkProcessor& proc;
};

class DragOut : public juce::Component, public juce::SettableTooltipClient
{
public:
    DragOut (BrkProcessor& p, int l) : proc (p), lane (l) { setTooltip ("Drag this clip into Ableton"); setMouseCursor (juce::MouseCursor::DraggingHandCursor); }
    void paint (juce::Graphics&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override { dragging = false; }
private:
    BrkProcessor& proc;
    int lane;
    bool dragging = false;
};

class LaneRow : public juce::Component, public juce::FileDragAndDropTarget
{
public:
    LaneRow (BrkEditor&, BrkProcessor&, int lane);
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    bool isInterestedInFileDrag (const juce::StringArray&) override;
    void fileDragEnter (const juce::StringArray&, int, int) override { dragOver = true; repaint(); }
    void fileDragExit (const juce::StringArray&) override { dragOver = false; repaint(); }
    void filesDropped (const juce::StringArray&, int, int) override;
    void refresh();
    void browse();
private:
    juce::Rectangle<int> waveArea() const;
    BrkEditor& ed;
    BrkProcessor& proc;
    const int lane;
    bool dragOver = false;
    juce::TextButton soloBtn { ">" }, clearBtn { "x" };
    DragOut dragOut;
    std::unique_ptr<juce::FileChooser> chooser;
};

class BrkEditor : public juce::AudioProcessorEditor,
                  private juce::ChangeListener,
                  private juce::Timer
{
public:
    explicit BrkEditor (BrkProcessor&);
    ~BrkEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    void selectLane (int lane);
    void setStatus (const juce::String& s, bool error = false);
    void refreshAll();

private:
    void changeListenerCallback (juce::ChangeBroadcaster*) override;
    void timerCallback() override;
    void buildSettingsPanel();
    void refreshRecipes();
    void layoutSettings();

    BrkProcessor& proc;
    woller::Look look;
    juce::TooltipWindow tips { this, 600 };

    juce::TextButton tplBtn[3];
    juce::ComboBox stripBox, buildBox, gapBox, orderBox, recipeBox;
    juce::Label stripLbl, buildLbl, gapLbl, orderLbl, recipeLbl;
    juce::TextButton saveRecipeBtn { "SAVE RECIPE" };
    TimelineView timeline;
    std::vector<std::unique_ptr<LaneRow>> rows;

    // settings for the selected lane
    juce::Label settingsTitle;
    struct Ctl { std::string key; std::unique_ptr<juce::Label> label; std::unique_ptr<juce::ComboBox> box; std::unique_ptr<juce::Slider> knob; };
    std::vector<Ctl> ctls;
    int builtFor = -1;

    juce::TextButton generateBtn { "GENERATE" }, resetBtn { "RESET ALL" }, previewBtn { "PREVIEW" }, loopBtn { "LOOP" }, saveAllBtn { "SAVE ALL" };
    juce::Label status;
    bool updating = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (BrkEditor)
};
