#pragma once

#include "Theme.h"
#include "PluginProcessor.h"

namespace ui
{
// Contextual editor for the selected pad(s). Essential sound controls come first; playback mode,
// choke and stem masks live in a collapsible secondary group. When several pads with
// different values are selected, each affected control says MIXED instead of showing one pad's value.
class PadInspector : public juce::Component
{
public:
    explicit PadInspector (FlayrChopProcessor&);

    void paint (juce::Graphics&) override;
    void resized() override;

    void refresh();
    void setAdvancedOpen (bool shouldBeOpen);
    bool isAdvancedOpen() const { return advancedOpen; }

    static int minimumHeightForWidth (int width);
    void setRangeAvailable (bool available);
    std::function<void (int)> onAssignRange;
    std::function<void()> onChanged; // an edit landed; the editor refreshes the rest of the UI

private:
    // A rotary that can say MIXED in its own value box when the selected pads disagree.
    struct MixedSlider : juce::Slider
    {
        MixedSlider() : juce::Slider (juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::TextBoxBelow) {}
        juce::String getTextFromValue (double value) override
        {
            return mixed ? "MIXED" : juce::Slider::getTextFromValue (value);
        }
        bool mixed = false;
    };

    struct Knob
    {
        MixedSlider slider;
        juce::Label label;
    };

    void setupKnob (Knob&, const juce::String& name);
    void layoutKnobs (juce::Rectangle<int>);
    void updateContext();
    void editPad (const std::function<void (chop::Pad&)>&, const juce::String& editName = "Pad settings");
    int primaryPad() const { return proc.selectedPad; }
    bool valueIsMixed (const std::function<float (const chop::Pad&)>&) const;
    void setMixed (Knob&, bool);

    FlayrChopProcessor& proc;
    int lastStemCount = -1;
    bool updating = false;
    bool advancedOpen = true;
    bool rangeAvailable = false, editingSlices = false;

    juce::Label title, info;
    juce::TextButton clearBtn { "CLEAR" }, favoriteBtn { "FAVORITE" }, noteBtn { "MIDI" };
    juce::TextButton advancedBtn { "MODE & STEMS" };

    Knob padGain, padPan, padFilter, padAttack, padRelease, padKey, padStretch;

    juce::Label playbackCaption;
    juce::ComboBox padMode, padChoke;
    juce::TextButton padReverse { "Reverse" }, speedMode { "Stretch" };
    juce::TextButton createSlice { "Create Slice at Playhead" }, assignRange { "Assign Waveform Range" };
    std::array<juce::TextButton, chop::kMaxStems> padStems;

    juce::Rectangle<int> secondaryArea;
};
} // namespace ui
