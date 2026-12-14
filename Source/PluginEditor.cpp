// Breakdown Mute (WOLLER) - editor.
#include "PluginEditor.h"

namespace
{
constexpr int W = 1000, H = 790;
const juce::StringArray kAudioExt { ".wav", ".aif", ".aiff", ".flac", ".mp3", ".ogg" };

juce::Font font (float size, bool bold = false)
{
    return juce::Font (juce::FontOptions (size, bold ? juce::Font::bold : juce::Font::plain));
}
} // namespace

// ================================================================ look
namespace woller
{
Look::Look()
{
    setColour (juce::ResizableWindow::backgroundColourId, bg);
    setColour (juce::TextButton::buttonColourId, panel2);
    setColour (juce::TextButton::textColourOffId, text);
    setColour (juce::TextButton::textColourOnId, juce::Colours::white);
    setColour (juce::ComboBox::backgroundColourId, panel2);
    setColour (juce::ComboBox::textColourId, text);
    setColour (juce::ComboBox::outlineColourId, line);
    setColour (juce::ComboBox::arrowColourId, red);
    setColour (juce::PopupMenu::backgroundColourId, panel);
    setColour (juce::PopupMenu::textColourId, text);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, redDim);
    setColour (juce::PopupMenu::highlightedTextColourId, juce::Colours::white);
    setColour (juce::Label::textColourId, text);
    setColour (juce::Slider::textBoxTextColourId, text);
    setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
    setColour (juce::TooltipWindow::backgroundColourId, panel2);
    setColour (juce::TooltipWindow::textColourId, text);
    setColour (juce::TooltipWindow::outlineColourId, redDim);
    setColour (juce::AlertWindow::backgroundColourId, panel);
    setColour (juce::AlertWindow::textColourId, text);
    setColour (juce::AlertWindow::outlineColourId, red);
    setColour (juce::TextEditor::backgroundColourId, bg);
    setColour (juce::TextEditor::textColourId, text);
    setColour (juce::TextEditor::outlineColourId, redDim);
    setColour (juce::TextEditor::focusedOutlineColourId, red);
}

void shinyPanel (juce::Graphics& g, juce::Rectangle<float> r, float corner)
{
    juce::ColourGradient gr (panel2, r.getX(), r.getY(), panel, r.getX(), r.getBottom(), false);
    g.setGradientFill (gr);
    g.fillRoundedRectangle (r, corner);
    // top gloss
    juce::ColourGradient gloss (juce::Colours::white.withAlpha (0.06f), r.getX(), r.getY(), juce::Colours::transparentWhite, r.getX(), r.getY() + juce::jmin (18.0f, r.getHeight() * 0.5f), false);
    g.setGradientFill (gloss);
    g.fillRoundedRectangle (r.reduced (1.0f), corner);
    g.setColour (line);
    g.drawRoundedRectangle (r.reduced (0.5f), corner, 1.0f);
}

void Look::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool over, bool down)
{
    auto r = b.getLocalBounds().toFloat().reduced (1.0f);
    const bool on = b.getToggleState();
    const bool big = (bool) b.getProperties().getWithDefault ("big", false);
    if (on || big)
    {
        // glowing red
        g.setColour (red.withAlpha (big ? 0.28f : 0.22f));
        g.fillRoundedRectangle (r.expanded (1.0f), 7.0f);
        juce::ColourGradient gr (on ? red.brighter (0.15f) : redDim.brighter (0.3f), r.getX(), r.getY(), on ? redDim : redDim.darker (0.5f), r.getX(), r.getBottom(), false);
        g.setGradientFill (gr);
        g.fillRoundedRectangle (r.reduced (1.0f), 6.0f);
    }
    else
    {
        juce::ColourGradient gr (panel2.brighter (over ? 0.12f : 0.05f), r.getX(), r.getY(), panel.darker (0.2f), r.getX(), r.getBottom(), false);
        g.setGradientFill (gr);
        g.fillRoundedRectangle (r, 6.0f);
    }
    g.setColour (juce::Colours::white.withAlpha (0.07f));
    g.fillRoundedRectangle (r.reduced (2.0f).withHeight (r.getHeight() * 0.42f), 5.0f);
    g.setColour (down ? juce::Colours::white : (on || over || big) ? red : redDim);
    g.drawRoundedRectangle (r, 6.0f, (on || big) ? 1.6f : 1.0f);
    if (! b.isEnabled())
    {
        g.setColour (bg.withAlpha (0.72f));
        g.fillRoundedRectangle (r.expanded (1.0f), 6.0f);
    }
}

void Look::drawButtonText (juce::Graphics& g, juce::TextButton& b, bool, bool)
{
    g.setFont (getTextButtonFont (b, b.getHeight()));
    g.setColour (b.getToggleState() ? juce::Colours::white : text);
    g.drawFittedText (b.getButtonText(), b.getLocalBounds().reduced (4, 2), juce::Justification::centred, 1);
}

void Look::drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox& box)
{
    auto r = juce::Rectangle<float> (0.0f, 0.0f, (float) w, (float) h).reduced (0.5f);
    juce::ColourGradient gr (panel2.brighter (0.05f), 0.0f, 0.0f, panel.darker (0.2f), 0.0f, (float) h, false);
    g.setGradientFill (gr);
    g.fillRoundedRectangle (r, 5.0f);
    g.setColour (box.hasKeyboardFocus (true) ? red : redDim);
    g.drawRoundedRectangle (r, 5.0f, 1.0f);
    juce::Path arrow;
    const float ax = (float) w - 14.0f, ay = (float) h * 0.5f;
    arrow.addTriangle (ax - 4.0f, ay - 2.0f, ax + 4.0f, ay - 2.0f, ax, ay + 3.0f);
    g.setColour (red);
    g.fillPath (arrow);
}

void Look::positionComboBoxText (juce::ComboBox& box, juce::Label& l)
{
    l.setBounds (6, 1, box.getWidth() - 24, box.getHeight() - 2);
    l.setFont (getComboBoxFont (box));
}

void Look::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float a0, float a1, juce::Slider&)
{
    const auto r = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (3.0f);
    const float rad = juce::jmin (r.getWidth(), r.getHeight()) * 0.5f, cx = r.getCentreX(), cy = r.getCentreY();
    const float ang = a0 + pos * (a1 - a0);
    juce::Path track, val;
    track.addCentredArc (cx, cy, rad - 2.0f, rad - 2.0f, 0.0f, a0, a1, true);
    val.addCentredArc (cx, cy, rad - 2.0f, rad - 2.0f, 0.0f, a0, ang, true);
    g.setColour (line);
    g.strokePath (track, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.setColour (red.withAlpha (0.3f));
    g.strokePath (val, juce::PathStrokeType (6.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.setColour (red);
    g.strokePath (val, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    const float kr = rad - 7.0f;
    juce::ColourGradient kg (panel2.brighter (0.25f), cx, cy - kr, bg, cx, cy + kr, false);
    g.setGradientFill (kg);
    g.fillEllipse (cx - kr, cy - kr, kr * 2.0f, kr * 2.0f);
    g.setColour (line);
    g.drawEllipse (cx - kr, cy - kr, kr * 2.0f, kr * 2.0f, 1.0f);
    juce::Path tick;
    tick.addRoundedRectangle (-1.5f, -kr + 2.0f, 3.0f, kr * 0.5f, 1.5f);
    g.setColour (juce::Colours::white);
    g.fillPath (tick, juce::AffineTransform::rotation (ang).translated (cx, cy));
}

void Look::drawPopupMenuBackground (juce::Graphics& g, int w, int h)
{
    g.fillAll (panel);
    g.setColour (redDim);
    g.drawRect (0, 0, w, h);
}
} // namespace woller

using namespace woller;

// ================================================================ timeline
void TimelineView::paint (juce::Graphics& g)
{
    auto area = getLocalBounds().toFloat();
    shinyPanel (g, area, 6.0f);
    auto r = area.reduced (10.0f, 8.0f);
    auto res = proc.getResult();
    const bool live = res != nullptr && res->ok;
    const auto st = bdm::computeStructure (proc.currentSettings());
    const int bars = live ? res->bars : st.bars, S = live ? res->stripBars : st.strip, B = live ? res->breatheBars : st.breathe;
    const double gapB = live ? res->gapBeats : st.gapBeats;
    const float dropW = 54.0f;
    auto lane = r.withTrimmedRight (dropW).withTrimmedTop (16.0f).withTrimmedBottom (14.0f);
    const float pxBar = lane.getWidth() / (float) bars;
    auto xAt = [&] (double barPos) { return lane.getX() + (float) barPos * pxBar; };

    // sections
    struct Sec { double a, b; const char* name; juce::Colour c; };
    const double gapBars = gapB / 4.0;
    const Sec secs[4] = { { 0, (double) S, "STRIP", redDim.withAlpha (0.45f) },
                          { (double) S, (double) (S + B), "BREATHE", panel2.brighter (0.08f) },
                          { (double) (S + B), bars - gapBars, "BUILD", red.withAlpha (0.35f) },
                          { bars - gapBars, (double) bars, "GAP", bg } };
    for (int i = 0; i < 4; ++i)
    {
        const auto& sc = secs[i];
        if (sc.b <= sc.a) continue;
        auto box = juce::Rectangle<float> (xAt (sc.a), lane.getY(), xAt (sc.b) - xAt (sc.a), lane.getHeight());
        if (i == 2)
        {
            juce::ColourGradient gr (redDim.withAlpha (0.25f), box.getX(), 0.0f, red.withAlpha (0.55f), box.getRight(), 0.0f, false);
            g.setGradientFill (gr);
        }
        else g.setColour (sc.c);
        g.fillRect (box);
        g.setColour (i == 3 ? red : line);
        g.drawRect (box, 1.0f);
        if (i < 3 && box.getWidth() > 50)
        {
            g.setColour (text.withAlpha (0.85f));
            g.setFont (font (11.0f, true));
            const double len = sc.b - sc.a;
            const int shown = (int) std::round (i == 2 ? len + gapBars : len);   // the gap is the end of the build
            const juce::String lbl = juce::String (sc.name) + "  " + juce::String (shown) + (shown == 1 ? " bar" : " bars");
            g.drawText (lbl, juce::Rectangle<int> ((int) box.getX() + 6, (int) r.getY() - 2, (int) box.getWidth() - 8, 16), juce::Justification::centredLeft);
        }
    }
    if (gapB > 0)
    {
        g.setColour (red);
        g.setFont (font (10.0f, true));
        g.drawText ("GAP", juce::Rectangle<int> ((int) xAt (bars - gapBars) - 30, (int) r.getY() - 2, 60, 16), juce::Justification::centred);
    }
    // drop marker
    {
        auto d = juce::Rectangle<float> (lane.getRight() + 6.0f, lane.getY(), dropW - 8.0f, lane.getHeight());
        g.setColour (red.withAlpha (0.25f));
        g.fillRoundedRectangle (d.expanded (2.0f), 5.0f);
        g.setColour (red);
        g.fillRoundedRectangle (d, 4.0f);
        g.setColour (juce::Colours::white);
        g.setFont (font (12.0f, true));
        g.drawText ("DROP", d.toNearestInt(), juce::Justification::centred);
    }
    // bar numbers
    g.setFont (font (10.0f));
    const int step = bars <= 8 ? 1 : bars <= 16 ? 2 : 4;
    for (int b = 0; b <= bars; ++b)
    {
        const float x = xAt (b);
        g.setColour (line.brighter (0.2f));
        g.drawVerticalLine ((int) x, lane.getBottom(), lane.getBottom() + 4.0f);
        if (b % step == 0 && b < bars)
        {
            g.setColour (grey);
            g.drawText (juce::String (b + 1), juce::Rectangle<int> ((int) x + 2, (int) lane.getBottom() + 1, 30, 13), juce::Justification::centredLeft);
        }
    }
    // energy curve (real loudness of the preview mix)
    if (live && ! res->energy.empty())
    {
        juce::Path p;
        const int n = (int) res->energy.size();
        const float beatPx = lane.getWidth() / (float) n;
        for (int i = 0; i < n; ++i)
        {
            const float x = lane.getX() + ((float) i + 0.5f) * beatPx, y = lane.getBottom() - 4.0f - res->energy[(size_t) i] * (lane.getHeight() - 10.0f);
            if (i == 0) p.startNewSubPath (lane.getX(), y);
            p.lineTo (x, y);
        }
        g.setColour (red.withAlpha (0.25f));
        g.strokePath (p, juce::PathStrokeType (5.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour (juce::Colour (0xffff5a6e));
        g.strokePath (p, juce::PathStrokeType (1.8f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour (juce::Colour (0xffff5a6e));
        g.setFont (font (10.0f));
        g.drawText ("energy", juce::Rectangle<int> ((int) lane.getRight() - 120, (int) lane.getBottom() + 1, 80, 13), juce::Justification::centredRight);
    }
    else
    {
        g.setColour (grey);
        g.setFont (font (12.0f));
        g.drawText ("Drop your loops into the lanes, then press GENERATE", lane.toNearestInt(), juce::Justification::centred);
    }
    // playhead
    if (live && proc.isPreviewing() && res->total > 0)
    {
        const float x = lane.getX() + lane.getWidth() * (float) proc.getPlayPosition() / (float) res->total;
        g.setColour (juce::Colours::white);
        g.fillRect (juce::Rectangle<float> (x - 1.0f, lane.getY() - 2.0f, 2.0f, lane.getHeight() + 4.0f));
    }
}

// ================================================================ drag out
void DragOut::paint (juce::Graphics& g)
{
    auto res = proc.getResult();
    const bool ok = res != nullptr && res->ok && res->active[(size_t) lane];
    auto r = getLocalBounds().toFloat().reduced (1.0f);
    juce::ColourGradient gr (ok ? red.brighter (0.1f) : panel2, r.getX(), r.getY(), ok ? redDim : panel, r.getX(), r.getBottom(), false);
    g.setGradientFill (gr);
    g.fillRoundedRectangle (r, 6.0f);
    g.setColour (ok ? red : line);
    g.drawRoundedRectangle (r, 6.0f, 1.2f);
    // arrow
    juce::Path a;
    const float cx = r.getCentreX(), cy = r.getCentreY();
    a.addRectangle (cx - 10.0f, cy - 2.0f, 12.0f, 4.0f);
    a.addTriangle (cx + 2.0f, cy - 7.0f, cx + 11.0f, cy, cx + 2.0f, cy + 7.0f);
    g.setColour (ok ? juce::Colours::white : grey.withAlpha (0.5f));
    g.fillPath (a);
}

void DragOut::mouseDrag (const juce::MouseEvent& e)
{
    if (dragging || e.getDistanceFromDragStart() < 4) return;
    auto f = proc.writeLaneForDrag (lane);
    if (! f.existsAsFile()) return;
    dragging = true;
    juce::DragAndDropContainer::performExternalDragDropOfFiles ({ f.getFullPathName() }, false, this, [this] { dragging = false; });
}

// ================================================================ lane row
LaneRow::LaneRow (BrkEditor& e, BrkProcessor& p, int l) : ed (e), proc (p), lane (l), dragOut (p, l)
{
    soloBtn.setTooltip ("Preview this lane on its own (click again for the full mix)");
    soloBtn.setClickingTogglesState (false);
    soloBtn.onClick = [this]
    {
        proc.setSolo (lane);
        if (proc.getSolo() >= 0 && ! proc.isPreviewing()) proc.setPreviewing (true);
    };
    addAndMakeVisible (soloBtn);
    addAndMakeVisible (dragOut);
    if (lane < bdm::kNumSources)
    {
        clearBtn.setTooltip ("Remove this clip");
        clearBtn.onClick = [this] { proc.clearLane (lane); };
        addAndMakeVisible (clearBtn);
    }
}

juce::Rectangle<int> LaneRow::waveArea() const
{
    return juce::Rectangle<int> (128, 6, getWidth() - 128 - 330, getHeight() - 12);
}

void LaneRow::resized()
{
    const int h = getHeight();
    clearBtn.setBounds (getWidth() - 34, (h - 26) / 2, 28, 26);
    dragOut.setBounds (getWidth() - 86, (h - 34) / 2, 48, 34);
    soloBtn.setBounds (getWidth() - 126, (h - 30) / 2, 36, 30);
}

void LaneRow::refresh()
{
    auto res = proc.getResult();
    soloBtn.setToggleState (proc.getSolo() == lane, juce::dontSendNotification);
    const bool active = res != nullptr && res->ok && res->active[(size_t) lane];
    soloBtn.setEnabled (active);
    clearBtn.setEnabled (proc.hasClip (lane));
    repaint();
}

static void drawWave (juce::Graphics& g, const bdm::Audio& a, juce::Rectangle<int> r, juce::Colour c, int from = 0, int to = -1)
{
    if (to < 0) to = a.size();
    if (to <= from || r.getWidth() <= 0) return;
    const float mid = (float) r.getCentreY(), half = (float) r.getHeight() * 0.5f;
    const double spp = (double) (to - from) / r.getWidth();
    float pk = 1e-4f;
    for (int i = from; i < to; i += 7) pk = juce::jmax (pk, std::abs (a.ch[0][(size_t) i]));
    const float scale = 1.0f / juce::jmax (pk, 0.25f);   // quiet lanes are drawn a bit bigger, but never louder than full scale
    g.setColour (c);
    const int stride = juce::jmax (1, (int) (spp / 24.0));
    for (int x = 0; x < r.getWidth(); ++x)
    {
        const int i0 = from + (int) (x * spp), i1 = juce::jmin (to, from + (int) ((x + 1) * spp) + 1);
        float mn = 0.0f, mx = 0.0f;
        for (int i = i0; i < i1; i += stride)
        {
            const float v = 0.5f * (a.ch[0][(size_t) i] + a.ch[1][(size_t) i]);
            mn = juce::jmin (mn, v);
            mx = juce::jmax (mx, v);
        }
        g.drawVerticalLine (r.getX() + x, mid - mx * scale * half, mid - mn * scale * half + 1.0f);
    }
}

void LaneRow::paint (juce::Graphics& g)
{
    const bool selected = proc.selectedLane == lane;
    auto all = getLocalBounds().toFloat();
    shinyPanel (g, all, 6.0f);
    if (selected)
    {
        g.setColour (red);
        g.drawRoundedRectangle (all.reduced (0.5f), 6.0f, 1.4f);
        g.fillRoundedRectangle (juce::Rectangle<float> (3.0f, 6.0f, 4.0f, all.getHeight() - 12.0f), 2.0f);
    }
    const auto& def = bdm::lanes()[(size_t) lane];
    auto res = proc.getResult();
    const bool live = res != nullptr && res->ok;
    const bool active = live && res->active[(size_t) lane];
    const bool source = lane < bdm::kNumSources;
    const bool has = source && proc.hasClip (lane);

    // name + clip info
    g.setColour (selected ? red : text);
    g.setFont (font (14.0f, true));
    g.drawText (def.name, juce::Rectangle<int> (14, 6, 110, 20), juce::Justification::centredLeft);
    g.setColour (grey);
    g.setFont (font (10.5f));
    juce::String sub;
    if (source) sub = has ? proc.getClipName (lane) : juce::String ("empty");
    else sub = lane == bdm::Pad ? "from Music" : "from Bass";
    g.drawFittedText (sub, juce::Rectangle<int> (14, 26, 110, 18), juce::Justification::centredLeft, 1);

    // waveform area
    auto wa = waveArea();
    g.setColour (bg);
    g.fillRoundedRectangle (wa.toFloat(), 4.0f);
    if (active)
    {
        const auto& a = res->lanes[(size_t) lane];
        // section lines
        auto xOf = [&] (int smp) { return wa.getX() + (int) ((double) smp / res->total * wa.getWidth()); };
        g.setColour (line.brighter (0.1f));
        for (int sm : { res->stripEnd, res->buildStart }) g.drawVerticalLine (xOf (sm), (float) wa.getY(), (float) wa.getBottom());
        if (res->gapBeats > 0)
        {
            g.setColour (red.withAlpha (0.12f));
            g.fillRect (juce::Rectangle<int> (xOf (res->gapStart), wa.getY(), wa.getRight() - xOf (res->gapStart), wa.getHeight()));
        }
        drawWave (g, a, wa.reduced (2, 3), source ? red : juce::Colour (0xffff6b7d));
        if (proc.isPreviewing() && (proc.getSolo() < 0 || proc.getSolo() == lane))
        {
            g.setColour (juce::Colours::white.withAlpha (0.8f));
            g.drawVerticalLine (xOf (proc.getPlayPosition()), (float) wa.getY(), (float) wa.getBottom());
        }
    }
    else if (has)
    {
        if (auto clip = proc.getClip (lane)) drawWave (g, *clip, wa.reduced (2, 3), grey.withAlpha (0.45f));
        g.setColour (text);
        g.setFont (font (12.0f, true));
        g.drawText (proc.isGenerated() ? "rendering..." : "press GENERATE", wa, juce::Justification::centred);
    }
    else if (source)
    {
        g.setColour (dragOver ? red : redDim);
        const float dash[2] = { 5.0f, 4.0f };
        juce::Path p;
        p.addRoundedRectangle (wa.toFloat().reduced (1.0f), 4.0f);
        juce::Path d;
        juce::PathStrokeType (1.2f).createDashedStroke (d, p, dash, 2);
        g.fillPath (d);
        g.setColour (dragOver ? text : grey);
        g.setFont (font (12.0f));
        g.drawText (def.hint + "  (or double-click to browse)", wa, juce::Justification::centred);
    }
    else
    {
        g.setColour (grey);
        g.setFont (font (12.0f));
        g.drawText (live ? juce::String (res->laneText[(size_t) lane]) : juce::String (def.hint), wa, juce::Justification::centred);
    }

    // summary
    auto sr = juce::Rectangle<int> (wa.getRight() + 10, 6, getWidth() - 126 - wa.getRight() - 16, getHeight() - 12);
    g.setFont (font (12.0f, true));
    g.setColour (active ? text : grey);
    juce::String line1 = live ? juce::String (res->laneText[(size_t) lane]) : juce::String();
    if (line1.isEmpty() && has) line1 = "ready";
    g.drawFittedText (line1, sr.removeFromTop (sr.getHeight() / 2), juce::Justification::centredLeft, 1);
    g.setFont (font (10.5f));
    g.setColour (grey);
    juce::String line2;
    if (source && live) line2 = res->loopInfo[(size_t) lane];
    if (line2.startsWith ("0") || line2.contains ("check")) g.setColour (red);
    g.drawFittedText (line2, sr, juce::Justification::centredLeft, 1);
}

void LaneRow::mouseDown (const juce::MouseEvent&) { ed.selectLane (lane); }

void LaneRow::mouseDoubleClick (const juce::MouseEvent& e)
{
    if (lane < bdm::kNumSources && waveArea().contains (e.getPosition())) browse();
}

void LaneRow::browse()
{
    chooser = std::make_unique<juce::FileChooser> ("Choose a " + juce::String (bdm::lanes()[(size_t) lane].name).toLowerCase() + " loop",
                                                   juce::File::getSpecialLocation (juce::File::userMusicDirectory), "*.wav;*.aif;*.aiff;*.flac;*.mp3;*.ogg");
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [this] (const juce::FileChooser& fc)
    {
        auto f = fc.getResult();
        if (! f.existsAsFile()) return;
        juce::String err;
        if (proc.loadFile (lane, f, err)) ed.setStatus ("Loaded " + f.getFileName() + " into " + bdm::lanes()[(size_t) lane].name);
        else ed.setStatus (err, true);
    });
}

bool LaneRow::isInterestedInFileDrag (const juce::StringArray& files)
{
    if (lane >= bdm::kNumSources) return false;
    for (auto& f : files)
        for (auto& ext : kAudioExt)
            if (f.endsWithIgnoreCase (ext)) return true;
    return false;
}

void LaneRow::filesDropped (const juce::StringArray& files, int, int)
{
    dragOver = false;
    ed.selectLane (lane);
    for (auto& f : files)
    {
        juce::String err;
        if (proc.loadFile (lane, juce::File (f), err)) { ed.setStatus ("Loaded " + juce::File (f).getFileName() + " into " + bdm::lanes()[(size_t) lane].name); break; }
        ed.setStatus (err, true);
    }
    repaint();
}

// ================================================================ editor
BrkEditor::BrkEditor (BrkProcessor& p) : AudioProcessorEditor (&p), proc (p), timeline (p)
{
    setLookAndFeel (&look);

    static const char* tplNames[3] = { "SHORT 8", "STANDARD 16", "LONG 32" };
    for (int i = 0; i < 3; ++i)
    {
        tplBtn[i].setButtonText (tplNames[i]);
        tplBtn[i].setRadioGroupId (101);
        tplBtn[i].setClickingTogglesState (true);
        tplBtn[i].onClick = [this, i] { if (! updating && tplBtn[i].getToggleState()) proc.setSetting ("template", i); };
        addAndMakeVisible (tplBtn[i]);
    }
    tplBtn[0].setTooltip ("8 bars: a quick reset");
    tplBtn[1].setTooltip ("16 bars: works for most tracks");
    tplBtn[2].setTooltip ("32 bars: a long, emotional break");

    auto setupBox = [this] (juce::ComboBox& box, juce::Label& lbl, const std::string& key, const juce::String& tip)
    {
        auto* pd = bdm::findParam (key);
        for (size_t i = 0; i < pd->choices.size(); ++i) box.addItem (pd->choices[i], (int) i + 1);
        box.setTooltip (tip);
        box.onChange = [this, &box, key] { if (! updating) proc.setSetting (key, box.getSelectedId() - 1); };
        addAndMakeVisible (box);
        lbl.setText (pd->label, juce::dontSendNotification);
        lbl.setFont (font (11.0f, true));
        lbl.setColour (juce::Label::textColourId, grey);
        addAndMakeVisible (lbl);
    };
    setupBox (stripBox, stripLbl, "strip", "How long elements take to drop out, one by one");
    setupBox (buildBox, buildLbl, "build", "How long the build-up into the drop is");
    setupBox (gapBox, gapLbl, "gap", "Silence right before the drop. It makes the drop hit harder");
    setupBox (orderBox, orderLbl, "order", "Which element leaves first during the strip");

    recipeLbl.setText ("Recipe", juce::dontSendNotification);
    recipeLbl.setFont (font (11.0f, true));
    recipeLbl.setColour (juce::Label::textColourId, grey);
    addAndMakeVisible (recipeLbl);
    recipeBox.setTooltip ("Load a saved set of settings (no audio)");
    recipeBox.onChange = [this]
    {
        if (updating || recipeBox.getSelectedId() <= 0) return;
        const auto n = recipeBox.getText();
        if (proc.loadRecipe (n)) setStatus ("Recipe loaded: " + n);
    };
    addAndMakeVisible (recipeBox);
    saveRecipeBtn.setTooltip ("Save these settings as a recipe you can load in any project");
    saveRecipeBtn.onClick = [this]
    {
        auto* w = new juce::AlertWindow ("Save recipe", "Name this recipe (it saves the settings, not the audio):", juce::MessageBoxIconType::NoIcon, this);
        w->setLookAndFeel (&look);
        w->addTextEditor ("name", proc.isBuiltInRecipe (proc.getCurrentRecipe()) ? juce::String() : proc.getCurrentRecipe());
        w->addButton ("SAVE", 1, juce::KeyPress (juce::KeyPress::returnKey));
        w->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
        juce::Component::SafePointer<BrkEditor> safe (this);
        w->enterModalState (true, juce::ModalCallbackFunction::create ([safe, w] (int r)
        {
            const auto name = w->getTextEditorContents ("name").trim();
            if (safe == nullptr || r != 1) return;
            if (name.isEmpty()) safe->setStatus ("Type a name for the recipe", true);
            else if (safe->proc.isBuiltInRecipe (name)) safe->setStatus ("That name is a built-in recipe - pick another", true);
            else if (safe->proc.saveRecipe (name)) { safe->refreshRecipes(); safe->setStatus ("Recipe saved: " + name); }
            else safe->setStatus ("Couldn't save the recipe", true);
        }), true);
    };
    addAndMakeVisible (saveRecipeBtn);

    addAndMakeVisible (timeline);
    for (int k = 0; k < bdm::kNumLanes; ++k)
    {
        rows.push_back (std::make_unique<LaneRow> (*this, proc, k));
        addAndMakeVisible (*rows.back());
    }

    settingsTitle.setFont (font (12.0f, true));
    settingsTitle.setColour (juce::Label::textColourId, red);
    addAndMakeVisible (settingsTitle);

    generateBtn.getProperties().set ("big", true);
    generateBtn.setTooltip ("Build the breakdown. After the first press it updates by itself when you change anything");
    generateBtn.onClick = [this]
    {
        bool any = false;
        for (int k = 0; k < bdm::kNumSources; ++k) any = any || proc.hasClip (k);
        if (! any) { setStatus ("Drop at least one loop into a lane first", true); return; }
        proc.generate();
        setStatus ("Generating... changes now update by themselves");
    };
    resetBtn.setTooltip ("Every setting back to default. Your clips stay loaded");
    resetBtn.onClick = [this] { proc.resetAll(); setStatus ("All settings reset - clips kept"); };
    previewBtn.setClickingTogglesState (false);
    previewBtn.setTooltip ("Play the breakdown through this track");
    previewBtn.onClick = [this]
    {
        if (! proc.hasResult()) { setStatus ("Press GENERATE first", true); return; }
        proc.setPreviewing (! proc.isPreviewing());
    };
    loopBtn.setTooltip ("Keep playing round and round. Changes swap in without restarting");
    loopBtn.onClick = [this] { proc.setLooping (! proc.isLooping()); };
    saveAllBtn.setTooltip ("Save every lane as a WAV into your Ableton User Library");
    saveAllBtn.onClick = [this]
    {
        juce::String where;
        auto dir = proc.saveAll (where);
        if (dir.isDirectory()) setStatus ("Saved to " + where);
        else setStatus (proc.hasResult() ? "Couldn't save - check the folder permissions" : "Press GENERATE first", true);
    };
    for (auto* b : { &generateBtn, &resetBtn, &previewBtn, &loopBtn, &saveAllBtn }) addAndMakeVisible (*b);

    status.setFont (font (12.0f));
    status.setColour (juce::Label::textColourId, grey);
    status.setJustificationType (juce::Justification::centredLeft);
    addAndMakeVisible (status);
    setStatus ("Drop your loops into the lanes (each lane gets its own clip), then press GENERATE");

    refreshRecipes();
    setSize (W, H);   // last: resized() lays out the rows, so they must exist first
    proc.addChangeListener (this);
    refreshAll();
    startTimerHz (30);
}

BrkEditor::~BrkEditor()
{
    stopTimer();
    proc.removeChangeListener (this);
    setLookAndFeel (nullptr);
}

void BrkEditor::paint (juce::Graphics& g)
{
    juce::ColourGradient bgGr (juce::Colour (0xff131317), 0.0f, 0.0f, bg, 0.0f, (float) H, false);
    g.setGradientFill (bgGr);
    g.fillAll();
    // header
    auto hdr = juce::Rectangle<float> (0.0f, 0.0f, (float) W, 56.0f);
    juce::ColourGradient hg (juce::Colour (0xff1c1c22), 0.0f, 0.0f, juce::Colour (0xff0d0d10), 0.0f, 56.0f, false);
    g.setGradientFill (hg);
    g.fillRect (hdr);
    g.setColour (red.withAlpha (0.35f));
    g.fillRect (juce::Rectangle<float> (0.0f, 54.0f, (float) W, 3.0f));
    g.setColour (red);
    g.fillRect (juce::Rectangle<float> (0.0f, 55.0f, (float) W, 1.0f));

    g.setFont (font (13.0f, true));
    g.setColour (red);
    g.drawText ("WOLLER", juce::Rectangle<int> (16, 8, 100, 16), juce::Justification::centredLeft);
    g.setFont (font (26.0f, true));
    g.setColour (red.withAlpha (0.25f));
    g.drawText ("BREAKDOWN MUTE", juce::Rectangle<int> (15, 23, 330, 30), juce::Justification::centredLeft);
    g.setColour (text);
    g.drawText ("BREAKDOWN MUTE", juce::Rectangle<int> (14, 22, 330, 30), juce::Justification::centredLeft);
    g.setFont (font (13.0f, true));
    g.setColour (grey);
    g.drawText ("v" + BrkProcessor::version(), juce::Rectangle<int> (262, 31, 80, 18), juce::Justification::centredLeft);

    g.setFont (font (20.0f, true));
    g.setColour (text);
    const auto bpmTxt = juce::String (proc.getBpm(), 1).trimCharactersAtEnd ("0").trimCharactersAtEnd (".") + " BPM";
    g.drawText (bpmTxt, juce::Rectangle<int> (W - 300, 10, 284, 24), juce::Justification::centredRight);
    g.setFont (font (11.0f));
    g.setColour (proc.isBpmFromHost() ? grey : red);
    g.drawText (proc.isBpmFromHost() ? "from Ableton" : "no tempo from the host yet - press play once", juce::Rectangle<int> (W - 300, 34, 284, 14), juce::Justification::centredRight);

    // settings panel background
    shinyPanel (g, juce::Rectangle<float> (14.0f, 592.0f, (float) W - 28.0f, 112.0f), 6.0f);
}

void BrkEditor::resized()
{
    for (int i = 0; i < 3; ++i) tplBtn[i].setBounds (14 + i * 102, 70, 98, 30);
    int x = 330;
    for (auto [box, lbl, w] : { std::tuple<juce::ComboBox*, juce::Label*, int> { &stripBox, &stripLbl, 92 }, { &buildBox, &buildLbl, 92 }, { &gapBox, &gapLbl, 92 }, { &orderBox, &orderLbl, 150 } })
    {
        lbl->setBounds (x - 2, 60, w, 14);
        box->setBounds (x, 76, w, 26);
        x += w + 8;
    }
    recipeLbl.setBounds (x + 6, 60, 120, 14);
    recipeBox.setBounds (x + 8, 76, W - 14 - 96 - (x + 8), 26);
    saveRecipeBtn.setBounds (W - 14 - 90, 74, 90, 30);

    timeline.setBounds (14, 110, W - 28, 92);
    for (int k = 0; k < bdm::kNumLanes; ++k) rows[(size_t) k]->setBounds (14, 208 + k * 54, W - 28, 50);

    settingsTitle.setBounds (24, 596, 400, 18);
    layoutSettings();

    auto bot = juce::Rectangle<int> (14, 712, W - 28, 44);
    generateBtn.setBounds (bot.removeFromLeft (200));
    bot.removeFromLeft (8);
    resetBtn.setBounds (bot.removeFromLeft (120));
    bot.removeFromLeft (24);
    previewBtn.setBounds (bot.removeFromLeft (130));
    bot.removeFromLeft (8);
    loopBtn.setBounds (bot.removeFromLeft (90));
    saveAllBtn.setBounds (bot.removeFromRight (150));
    status.setBounds (14, 760, W - 28, 24);
}

void BrkEditor::selectLane (int lane)
{
    proc.selectedLane = juce::jlimit (0, bdm::kNumLanes - 1, lane);
    buildSettingsPanel();
    for (auto& r : rows) r->repaint();
}

void BrkEditor::setStatus (const juce::String& s, bool error)
{
    status.setText (s, juce::dontSendNotification);
    status.setColour (juce::Label::textColourId, error ? red : grey);
}

void BrkEditor::buildSettingsPanel()
{
    const int lane = proc.selectedLane;
    if (builtFor != lane)
    {
        builtFor = lane;
        ctls.clear();
        for (auto& pd : bdm::lanes()[(size_t) lane].params)
        {
            Ctl c;
            c.key = pd.key;
            c.label = std::make_unique<juce::Label>();
            c.label->setText (pd.label, juce::dontSendNotification);
            c.label->setFont (font (11.0f, true));
            c.label->setColour (juce::Label::textColourId, grey);
            c.label->setJustificationType (juce::Justification::centred);
            addAndMakeVisible (*c.label);
            const std::string key = pd.key;
            if (pd.type == bdm::ParamType::Choice)
            {
                c.box = std::make_unique<juce::ComboBox>();
                for (size_t i = 0; i < pd.choices.size(); ++i) c.box->addItem (pd.choices[i], (int) i + 1);
                auto* bx = c.box.get();
                c.box->onChange = [this, bx, key] { if (! updating) proc.setSetting (key, bx->getSelectedId() - 1); };
                addAndMakeVisible (*c.box);
            }
            else
            {
                c.knob = std::make_unique<juce::Slider> (juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::TextBoxBelow);
                c.knob->setRange (pd.minV, pd.maxV, pd.maxV - pd.minV > 100 ? 1.0 : 0.5);
                if (pd.suffix == " Hz") c.knob->setSkewFactorFromMidPoint (std::sqrt (pd.minV * pd.maxV));
                c.knob->setTextValueSuffix (pd.suffix);
                c.knob->setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
                c.knob->setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
                c.knob->setColour (juce::Slider::textBoxTextColourId, text);
                c.knob->setColour (juce::Slider::textBoxHighlightColourId, redDim);
                c.knob->setTextBoxStyle (juce::Slider::TextBoxBelow, false, 80, 16);
                c.knob->setDoubleClickReturnValue (true, pd.def);
                c.knob->setTooltip ("Double-click to reset");
                auto* kn = c.knob.get();
                c.knob->onValueChange = [this, kn, key] { if (! updating) proc.setSetting (key, kn->getValue()); };
                addAndMakeVisible (*c.knob);
            }
            ctls.push_back (std::move (c));
        }
        layoutSettings();
    }
    settingsTitle.setText (juce::String (bdm::lanes()[(size_t) lane].name) + " SETTINGS", juce::dontSendNotification);
    updating = true;
    for (auto& c : ctls)
    {
        if (c.box != nullptr) c.box->setSelectedId ((int) std::lround (proc.getSetting (c.key)) + 1, juce::dontSendNotification);
        if (c.knob != nullptr) c.knob->setValue (proc.getSetting (c.key), juce::dontSendNotification);
    }
    updating = false;
}

void BrkEditor::layoutSettings()
{
    int x = 30;
    for (auto& c : ctls)
    {
        const int w = c.box != nullptr ? 150 : 96;
        c.label->setBounds (x, 620, w, 16);
        if (c.box != nullptr) c.box->setBounds (x, 646, w, 28);
        if (c.knob != nullptr) c.knob->setBounds (x + (w - 76) / 2, 636, 76, 64);
        x += w + 22;
    }
}

void BrkEditor::refreshRecipes()
{
    updating = true;
    recipeBox.clear (juce::dontSendNotification);
    const auto names = proc.getRecipeNames();
    int id = 1;
    for (auto& n : names)
    {
        if (n == "Standard") { recipeBox.addSectionHeading ("Built in"); }
        if (! proc.isBuiltInRecipe (n) && id > 1 && proc.isBuiltInRecipe (names[id - 2])) recipeBox.addSectionHeading ("Yours");
        recipeBox.addItem (n, id++);
    }
    const int idx = names.indexOf (proc.getCurrentRecipe());
    if (idx >= 0) recipeBox.setSelectedId (idx + 1, juce::dontSendNotification);
    else recipeBox.setText (proc.getCurrentRecipe(), juce::dontSendNotification);
    updating = false;
}

void BrkEditor::refreshAll()
{
    updating = true;
    const int tp = (int) std::lround (proc.getSetting ("template"));
    for (int i = 0; i < 3; ++i) tplBtn[i].setToggleState (i == tp, juce::dontSendNotification);
    stripBox.setSelectedId ((int) std::lround (proc.getSetting ("strip")) + 1, juce::dontSendNotification);
    buildBox.setSelectedId ((int) std::lround (proc.getSetting ("build")) + 1, juce::dontSendNotification);
    gapBox.setSelectedId ((int) std::lround (proc.getSetting ("gap")) + 1, juce::dontSendNotification);
    orderBox.setSelectedId ((int) std::lround (proc.getSetting ("order")) + 1, juce::dontSendNotification);
    const auto names = proc.getRecipeNames();
    const int idx = names.indexOf (proc.getCurrentRecipe());
    if (idx >= 0 && recipeBox.getSelectedId() != idx + 1) recipeBox.setSelectedId (idx + 1, juce::dontSendNotification);
    previewBtn.setToggleState (proc.isPreviewing(), juce::dontSendNotification);
    previewBtn.setButtonText (proc.isPreviewing() ? "STOP" : "PREVIEW");
    loopBtn.setToggleState (proc.isLooping(), juce::dontSendNotification);
    updating = false;
    buildSettingsPanel();
    for (auto& r : rows) r->refresh();
    timeline.repaint();
    repaint (0, 0, W, 58);
}

void BrkEditor::changeListenerCallback (juce::ChangeBroadcaster*) { refreshAll(); }

void BrkEditor::timerCallback()
{
    if (previewBtn.getToggleState() != proc.isPreviewing()) refreshAll();
    if (proc.isPreviewing())
    {
        timeline.repaint();
        for (auto& r : rows) r->repaint();
    }
}
