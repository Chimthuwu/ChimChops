#pragma once

#include "Theme.h"
#include "PluginProcessor.h"

namespace ui
{
// Compact stem channel strip: one channel per stem, separate/remove actions, no permanent full
// panel. Mutual mute/solo state stays visible through the button states.
class StemMixer : public juce::Component
{
public:
    explicit StemMixer (FlayrChopProcessor&);

    void paint (juce::Graphics&) override;
    void resized() override;

    void refresh();

private:
    void attachStrip (int index);
    void detachStrip (int index);

    struct Strip
    {
        juce::Label name;
        juce::Slider level { juce::Slider::LinearHorizontal, juce::Slider::NoTextBox };
        juce::TextButton mute { "M" }, solo { "S" };
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> levelAtt;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> muteAtt, soloAtt;
    };

    FlayrChopProcessor& proc;
    juce::Label title;
    juce::TextButton separateBtn { "SEPARATE STEMS" }, removeBtn { "REMOVE" };
    std::array<Strip, chop::kMaxStems> strips;
};
} // namespace ui
