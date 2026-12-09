#pragma once

#include "Theme.h"
#include "PluginProcessor.h"

namespace ui
{
// One pad. Neutral surface, a slice thumbnail, a restrained identity tint, and live activity while
// its voice plays. Selection is an accent edge plus a corner marker, so colour is never the only cue.
class PadCell : public juce::Component
{
public:
    PadCell (FlayrChopProcessor& p, int slotIndex) : proc (p), slot (slotIndex) {}

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;

    int index() const { return proc.bank * chop::kPadsPerBank + slot; }
    float level = 0.0f;
    int dropHover = -1;

    std::function<void()> onSelect;
    std::function<void (const juce::MouseEvent&)> onDragOut;
    std::function<void (int toPad, bool copy)> onDropOnPad;
    std::function<int (juce::Point<int> screenPos)> padAtScreen;

private:
    void drawThumbnail (juce::Graphics&, juce::Rectangle<float>, int pad) const;

    FlayrChopProcessor& proc;
    const int slot;
    int playingNote = -1;
    bool dragging = false, keepSelection = false;
};

// The follow-MIDI host test looks pads up by this name; keep it as the public type for a pad cell.
using PadButton = PadCell;

class PadGrid : public juce::Component
{
public:
    explicit PadGrid (FlayrChopProcessor&);

    void paint (juce::Graphics&) override;
    void resized() override;

    void refresh(); // bank state, pads, favourite / mode text
    void updateLevels (const std::array<float, chop::kNumPads>& targets);

    std::function<void()> onChanged;
    std::function<void (const juce::MouseEvent&)> onDragOut;

private:
    FlayrChopProcessor& proc;
    std::array<juce::TextButton, chop::kNumBanks> bankBtns;
    std::vector<std::unique_ptr<PadCell>> cells;
    std::array<float, chop::kNumPads> levels {};
};
} // namespace ui
