#pragma once

#include "PluginProcessor.h"
#include "Theme.h"

namespace ui
{
// The appearance popover opened by the transport's gear. It is deliberately small and contextual:
// four master controls, a live preview of the waveform gradient, three presets and a reset. It owns
// no theme logic of its own - it writes ThemeSettings into the processor's shared theme and the
// editor repaints everything from there.
class AppearancePanel : public juce::Component
{
public:
    explicit AppearancePanel (FlayrChopProcessor&);

    void paint (juce::Graphics&) override;
    void resized() override;

    void refreshFromTheme();
    void setPanelVisible (bool);

    std::function<void()> onChanged;   // the palette changed: apply it to the whole editor
    std::function<void()> onDismissed; // closed by its own button

    static constexpr int preferredWidth = 336;
    static constexpr int preferredHeightBase = 296;
    // The standalone app adds a row for its audio / MIDI settings (the window no longer has an Options menu).
    static int preferredHeight() { return preferredHeightBase + (FlayrChopProcessor::showAudioSettings ? 30 : 0); }

private:
    FlayrChopProcessor& proc;

    juce::Slider hue { juce::Slider::LinearHorizontal, juce::Slider::NoTextBox };
    juce::Slider saturation { juce::Slider::LinearHorizontal, juce::Slider::NoTextBox };
    juce::Slider contrast { juce::Slider::LinearHorizontal, juce::Slider::NoTextBox };
    juce::Slider glow { juce::Slider::LinearHorizontal, juce::Slider::NoTextBox };

    juce::TextButton resetBtn { "RESET" };
    juce::TextButton flayrBtn { "FLAYR" }, ultraBtn { "ULTRAVIOLET" }, cyberBtn { "CYBER" };
    juce::TextButton closeBtn { "x" };
    juce::TextButton multicolourBtn { "MULTICOLOUR WAVEFORM" };
    juce::TextButton audioBtn { "AUDIO / MIDI SETTINGS..." };

    juce::Rectangle<int> previewArea;
    bool updating = false;

    void apply();
    void setPreset (ThemeSettings);

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AppearancePanel)
};
} // namespace ui
