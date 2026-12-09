#pragma once

#include "Theme.h"
#include "PluginProcessor.h"

namespace ui
{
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
    void setCompact (bool shouldBeCompact);

    std::function<void()> onLoad, onExport, onPlayToggle, onCancel;

private:
    FlayrChopProcessor& proc;
    juce::TextButton loadBtn { "LOAD" }, exportBtn { "EXPORT" }, playBtn { "PLAY" }, cancelBtn { "CANCEL" };
    juce::Label fileLabel, statusLabel, timeLabel;
    double progressValue = -1.0;
    juce::ProgressBar progressBar { progressValue };
    bool compact = false;
};
} // namespace ui
