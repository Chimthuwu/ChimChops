#pragma once

#include "Theme.h"
#include "PluginProcessor.h"

namespace ui
{
// Detected key/tempo on the left of each arrow, target values on the right. Confidence is marked,
// not hidden, and the correction tools (alternatives, tap, half/double, key shift) sit with it.
class AnalysisBar : public juce::Component
{
public:
    explicit AnalysisBar (FlayrChopProcessor&);

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;

    void refresh();
    void updateDynamic(); // the timer-driven readouts only

    std::function<void()> onChanged;

private:
    void showBpmMenu();
    void showKeyMenu();
    void tap();
    void setTargetKey (int key);

    FlayrChopProcessor& proc;

    juce::Label keyFrom, keyArrow, bpmFrom, bpmArrow, bpmTo, renderLabel;
    juce::ComboBox keyTo, tempoMode;
    juce::TextButton keyDown { "-" }, keyUp { "+" }, halfBtn { "/2" }, doubleBtn { "x2" }, tapBtn { "TAP" };
    juce::TextButton pitchTimeBtn { "HQ STRETCH" }, formantBtn { "FORMANT" };
    juce::Slider manualTempo { juce::Slider::IncDecButtons, juce::Slider::TextBoxLeft };
    std::vector<double> taps;

    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> tempoModeAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> pitchTimeAtt, formantAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> manualTempoAtt;
};
} // namespace ui
