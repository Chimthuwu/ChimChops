#pragma once

#include "Theme.h"
#include "PluginProcessor.h"

namespace ui
{
// The waveform workspace toolbar, grouped by purpose (VIEW / EDIT / DISPLAY) instead of one long row
// of equally weighted buttons. It owns no editing logic: every action is a callback to the editor.
class WaveformToolbar : public juce::Component
{
public:
    explicit WaveformToolbar (FlayrChopProcessor&);

    void paint (juce::Graphics&) override;
    void resized() override;

    void setSnap (bool on);
    bool isSnapOn() const { return snapBtn.getToggleState(); }
    void setViewButtons (bool stemsAvailable, bool stemView);

    std::function<void()> onZoomOut, onZoomIn, onFit, onNudgeLeft, onNudgeRight, onSelectAll, onDelete;
    std::function<void (int)> onClear;       // 0 = this bank, 1 = all, 2 = all but favourites
    std::function<void (bool)> onViewChanged; // false = mix, true = stems
    std::function<void()> onSnapChanged;

private:
    FlayrChopProcessor& proc;
    juce::TextButton zoomOutBtn { "-" }, zoomInBtn { "+" }, fitBtn { "FIT" };
    juce::TextButton nudgeLeftBtn { "<" }, nudgeRightBtn { ">" };
    juce::TextButton selectAllBtn { "SELECT ALL" }, deleteBtn { "DELETE" }, moreBtn { "..." };
    juce::TextButton snapBtn { "TRANSIENT" }, mixBtn { "MIX" }, stemsBtn { "STEMS" };
    juce::Rectangle<int> viewCaption, editCaption, snapCaption, displayCaption;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (WaveformToolbar)
};
} // namespace ui
