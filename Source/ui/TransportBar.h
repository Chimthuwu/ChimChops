#pragma once

#include "Theme.h"
#include "PluginProcessor.h"

namespace ui
{
// Appearance cog: vector-drawn, no emoji and no stock button chrome.
class GearButton : public juce::Button
{
public:
    explicit GearButton (FlayrChopProcessor& p) : juce::Button ("appearance"), proc (p)
    {
        setTooltip ("Appearance: colour, contrast and glow");
    }
    void paintButton (juce::Graphics&, bool over, bool down) override;

private:
    FlayrChopProcessor& proc;
};

// Source and transport: sample name, load/export, play/stop and the position readout, plus
// background work status. It stays one shallow strip so the waveform keeps the height.
class TransportBar : public juce::Component
{
public:
    explicit TransportBar (FlayrChopProcessor&);

    void paint (juce::Graphics&) override;
    void resized() override;

    void refresh();
    void updatePosition (double seconds, double length);
    static constexpr int barHeight = 80;

    std::function<void()> onLoad, onExport, onKit, onPlayToggle, onCancel, onAppearance;
    juce::Rectangle<int> gearBounds() const { return gear.getBounds(); }

private:
    FlayrChopProcessor& proc;
    GearButton gear { proc };
    juce::ImageComponent logo;
    juce::TextButton loadBtn { "LOAD" }, exportBtn { "EXPORT" }, kitBtn { "KIT" }, playBtn { "PLAY" }, cancelBtn { "CANCEL" };
    juce::Label fileLabel, metaLabel, statusLabel, timeLabel;
    double progressValue = -1.0;
    juce::ProgressBar progressBar { progressValue };
    int logoDividerX = 0, detailsDividerX = 0;
};
} // namespace ui
