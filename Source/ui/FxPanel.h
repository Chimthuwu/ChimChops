#pragma once

#include "Theme.h"
#include "PluginProcessor.h"

namespace ui
{
// The selected pad's channel strip: a 5-band parametric EQ drawn as a curve you drag, the effects
// (drive, bitcrush, chorus, delay, reverb) and the output bus the pad is routed to. Edits go to every
// selected pad, like the inspector's.
class FxPanel : public juce::Component
{
public:
    explicit FxPanel (FlayrChopProcessor&);
    ~FxPanel() override;

    void paint (juce::Graphics&) override;
    void resized() override;

    void refresh();
    static int minimumHeight();

    std::function<void()> onChanged;

private:
    class EqCurve;
    struct Knob
    {
        juce::Slider slider { juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::TextBoxBelow };
        juce::Label label;
    };

    void setupKnob (Knob&, const juce::String& name, double lo, double hi, double step, const juce::String& suffix = {});
    void editFx (const std::function<void (chop::PadFx&)>&, const juce::String& editName);

    FlayrChopProcessor& proc;
    bool updating = false;

    juce::Label title, info, outLabel;
    juce::ComboBox outSelect;
    juce::TextButton resetEq { "RESET EQ" }, resetFx { "RESET FX" };
    std::unique_ptr<EqCurve> curve;
    Knob drive, crush, chorus, delayMix, delayTime, delayFeedback, reverbMix, reverbSize;
    juce::Rectangle<int> fxArea;
    std::array<juce::Rectangle<int>, 3> groupBox; // drive+crush / chorus+delay / reverb captions

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (FxPanel)
};
} // namespace ui
