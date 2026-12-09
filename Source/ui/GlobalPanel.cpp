#include "GlobalPanel.h"

using namespace chop;

namespace ui
{
GlobalPanel::GlobalPanel (FlayrChopProcessor& p) : proc (p)
{
    setupKnob (volume, "VOLUME", "volume");
    setupKnob (filter, "FILTER", "filter");
    filter.slider.getProperties().set ("bipolar", true);
    filter.slider.setTooltip ("Left: low-pass. Right: high-pass.");
    setupKnob (velocity, "VELOCITY", "velocity");

    addAndMakeVisible (monoBtn);
    monoBtn.setClickingTogglesState (true);
    monoBtn.setTooltip ("One pad at a time");
    monoAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, "mono", monoBtn);

    addAndMakeVisible (keysBtn);
    keysBtn.setClickingTogglesState (true);
    keysBtn.setTooltip ("Play the selected pad across the keyboard (C3 = original). HQ Stretch keeps every note the same length.");
    keysAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, "keys", keysBtn);

    addAndMakeVisible (followBtn);
    followBtn.setButtonText ("FOLLOW");
    followBtn.setClickingTogglesState (true);
    followBtn.setTooltip ("A pad played from your controller or the DAW becomes the selected pad");
    followBtn.onClick = [this] { proc.followMidiUI = followBtn.getToggleState(); };

    addAndMakeVisible (quantizeLabel);
    quantizeLabel.setFont (font (textCaption, true));
    quantizeLabel.setColour (juce::Label::textColourId, dim);
    quantizeLabel.setText ("QUANTIZE", juce::dontSendNotification);
    addAndMakeVisible (quantize);
    quantize.addItemList ({ "Off", "1/32", "1/16", "1/8", "1/4", "1/2", "1 Bar" }, 1);
    quantizeAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, "quantize", quantize);

    addAndMakeVisible (chopLabel);
    chopLabel.setFont (font (textCaption, true));
    chopLabel.setColour (juce::Label::textColourId, dim);
    chopLabel.setText ("AUTO-CHOP", juce::dontSendNotification);

    addAndMakeVisible (chopMode);
    chopMode.addItemList ({ "Find samples", "Every beat", "Every 2 beats", "Every bar", "Even", "Slicer from playhead",
                            "Random", "Key shift pad" }, 1);
    chopMode.onChange = [this] {
        proc.chopModeUI = juce::jmax (0, chopMode.getSelectedId() - 1);
        const bool slicer = proc.chopModeUI == 5;
        chopSpacing.setVisible (slicer);
        chopCount.setVisible (! slicer && proc.chopModeUI != 7);
        resized();
        if (onChanged) onChanged();
    };

    addChildComponent (chopSpacing);
    for (auto [name, beats] : std::initializer_list<std::pair<const char*, int>> { { "1/16", 1 }, { "1/8", 2 }, { "1/4 (beat)", 4 },
                                                                                   { "1/2 bar", 8 }, { "1 bar", 16 }, { "2 bars", 32 }, { "4 bars", 64 } })
        chopSpacing.addItem (juce::String ("Every ") + name, beats);
    chopSpacing.setSelectedId (4, juce::dontSendNotification);

    addAndMakeVisible (chopCount);
    for (int c : { 4, 8, 16, 32, 64 })
        chopCount.addItem (juce::String (c) + " pads", c);
    chopCount.onChange = [this] { proc.chopCountUI = chopCount.getSelectedId(); };

    addAndMakeVisible (chopBtn);
    chopBtn.setTooltip ("Chop again, starting at the current bank");
    chopBtn.getProperties().set ("primary", true);
    chopBtn.onClick = [this] { if (onRunChop) onRunChop(); };
}

void GlobalPanel::setupKnob (Knob& k, const juce::String& name, const juce::String& paramId)
{
    addAndMakeVisible (k.slider);
    k.slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 80, 15);
    addAndMakeVisible (k.label);
    k.label.setText (name, juce::dontSendNotification);
    k.label.setFont (font (9.5f, true));
    k.label.setColour (juce::Label::textColourId, dim);
    k.label.setJustificationType (juce::Justification::centred);
    k.attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, paramId, k.slider);
}

void GlobalPanel::refresh()
{
    const int mode = juce::jmax (0, proc.chopModeUI);
    chopMode.setSelectedId (mode + 1, juce::dontSendNotification);
    chopCount.setSelectedId (proc.chopCountUI, juce::dontSendNotification);
    const bool slicer = mode == 5;
    chopSpacing.setVisible (slicer);
    chopCount.setVisible (! slicer && mode != 7);
    resized(); // the auto-chop row re-shares its width with the visible combos
    followBtn.setToggleState (proc.followMidiUI, juce::dontSendNotification);
    chopBtn.setEnabled (proc.hasSample());
    chopBtn.setButtonText (proc.hasSample() ? "AUTO-CHOP" : "LOAD A TRACK");
}

void GlobalPanel::resized()
{
    auto r = getLocalBounds().reduced (12, 9);

    auto knobs = r.removeFromTop (80);
    const int kw = knobs.getWidth() / 3;
    for (auto* k : { &volume, &filter, &velocity })
    {
        auto c = knobs.removeFromLeft (kw).reduced (2, 0);
        k->label.setBounds (c.removeFromTop (13));
        k->slider.setBounds (c);
    }

    r.removeFromTop (6);
    auto row = r.removeFromTop (26);
    const int bw = row.getWidth() / 3;
    monoBtn.setBounds (row.removeFromLeft (bw).reduced (1, 1));
    keysBtn.setBounds (row.removeFromLeft (bw).reduced (1, 1));
    followBtn.setBounds (row.reduced (1, 1));

    r.removeFromTop (8);
    auto q = r.removeFromTop (24);
    quantizeLabel.setBounds (q.removeFromLeft (74));
    quantize.setBounds (q.reduced (1, 0));

    r.removeFromTop (8);
    chopLabel.setBounds (r.removeFromTop (12));
    r.removeFromTop (4);
    // Only the combos that apply to the current mode are on screen, so the row shares its width
    // between them instead of leaving a blank slot.
    auto c1 = r.removeFromTop (26);
    constexpr int gapW = 5;
    juce::Component* cells[] = { &chopMode, &chopCount, &chopSpacing };
    int visible = 0;
    for (auto* c : cells)
        visible += c->isVisible() ? 1 : 0;

    const int weightSum = visible >= 3 ? 4 : (visible == 2 ? 2 : 1);
    const int available = c1.getWidth() - gapW * juce::jmax (0, visible - 1);
    auto place = [&] (juce::Component& c, int weight) {
        if (! c.isVisible() || weightSum == 0)
            return;
        c.setBounds (c1.removeFromLeft (available * weight / weightSum).reduced (1, 1));
        c1.removeFromLeft (gapW);
    };
    place (chopMode, visible >= 3 ? 2 : 1);
    place (chopCount, 1);
    place (chopSpacing, 1);

    r.removeFromTop (8);
    chopBtn.setBounds (r.removeFromTop (26).reduced (1, 1));
}

void GlobalPanel::paint (juce::Graphics& g)
{
    // The workspace tab already names this section; no second heading inside it.
    juce::ignoreUnused (g);
}
} // namespace ui
