#pragma once

#include "Theme.h"
#include "PluginProcessor.h"

namespace ui
{
// A single unified mixer surface: one channel per stem, each with its identity colour, a static
// waveform preview built from the stem's precomputed envelope, a neon level rail with a dB readout,
// and mute/solo. Everything still writes the existing APVTS parameters through the same attachments,
// so automation and the audio-thread mixing are untouched.
class StemMixer : public juce::Component
{
public:
    explicit StemMixer (FlayrChopProcessor&, bool docked = false);

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;

    void refresh();

    // The editor sizes the mixer from this, so the waveform keeps as much height as possible.
    int preferredHeight (int width) const;
    bool isExpanded() const { return expanded; }

    std::function<void()> onHeightChanged;

private:
    void attachStrip (int index);
    void detachStrip (int index);
    int channelAt (juce::Point<float>) const;

    struct Strip
    {
        juce::Slider level { juce::Slider::LinearHorizontal, juce::Slider::NoTextBox };
        juce::TextButton mute { "M" }, solo { "S" };
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> levelAtt;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> muteAtt, soloAtt;
        juce::Rectangle<int> cell, preview, readout;
    };

    void paintChannel (juce::Graphics&, int index);

    FlayrChopProcessor& proc;
    const bool compact;
    juce::TextButton separateBtn { "SEPARATE STEMS" }, removeBtn { "REMOVE" }, expandBtn { "MORE" };
    std::array<Strip, chop::kMaxStems> strips;
    bool expanded = false;
    int hovered = -1;

    juce::Rectangle<int> headerArea, bodyArea;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (StemMixer)
};
} // namespace ui
