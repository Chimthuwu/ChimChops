#pragma once

#include "Theme.h"
#include "PluginProcessor.h"

namespace ui
{
// Rhythmic patterns for the pads: push a tile and the chosen pads start playing in that rhythm,
// in time with the host. The drag chip hands the same pattern, as a MIDI clip on the pads' notes,
// to the DAW's piano roll.
class PatternPanel : public juce::Component
{
public:
    explicit PatternPanel (FlayrChopProcessor&);
    ~PatternPanel() override;

    void paint (juce::Graphics&) override;
    void resized() override;

    void refresh();
    void tick(); // from the editor's timer: moves the step indicator

    static int minimumHeight();

    std::function<void()> onChanged;
    std::function<void()> onDragOut; // the drag chip was pulled: export and start the file drag

private:
    class Tile;
    class DragChip;
    void choose (int index);
    void updateSources();

    FlayrChopProcessor& proc;
    std::vector<std::unique_ptr<Tile>> tiles;
    juce::TextButton runBtn { "START" };
    juce::ComboBox rate;
    juce::Slider gate { juce::Slider::LinearHorizontal, juce::Slider::TextBoxRight };
    juce::Label rateLabel, gateLabel;
    std::unique_ptr<DragChip> chip;
    juce::Rectangle<int> sourceArea, stepArea;
    juce::String sourceText;
    int lastStep = -2;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PatternPanel)
};
} // namespace ui
