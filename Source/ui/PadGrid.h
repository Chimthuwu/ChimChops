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
    PadCell (FlayrChopProcessor&, int absolutePad);
    ~PadCell() override;

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;

    bool keyPressed (const juce::KeyPress&) override;
    bool keyStateChanged (bool) override;
    void focusGained (FocusChangeType) override;
    void focusLost (FocusChangeType) override;

    int index() const noexcept { return pad; }
    float level = 0.0f;

    void setDropHighlighted (bool highlight) { if (dropHighlighted != highlight) { dropHighlighted = highlight; repaint(); } }

    std::function<void()> onSelect;
    std::function<void (const juce::MouseEvent&)> onDragOut;
    std::function<void (int toPad, bool copy)> onDropOnPad;
    std::function<int (juce::Point<int> screenPos)> padAtScreen;
    std::function<void (int)> onHoverPad;

private:
    void paintThumbnail (juce::Graphics&, juce::Rectangle<int>);
    void drawThumbnail (juce::Graphics&, juce::Rectangle<float>, int pad) const;

    FlayrChopProcessor& proc;
    void select (bool additive);
    void startNote();
    void stopNote();
    void showMenu();

    const int pad;
    int dropTarget = -1;
    bool auditioning = false;
    bool dragging = false, keepSelection = false, dropHighlighted = false, keyboardAudition = false;
    juce::Image thumbnail;
    const chop::LoadedSample* thumbnailSample = nullptr;
    double thumbnailStart = -1.0, thumbnailEnd = -1.0;
    int thumbnailTheme = -1;
    bool thumbnailReversed = false;
};

// The follow-MIDI host test looks pads up by this name; keep it as the public type for a pad cell.
using PadButton = PadCell;

class PadGrid : public juce::Component
{
public:
    PadGrid (FlayrChopProcessor&, int bankIndex);

    int padAtScreen (juce::Point<int>) const;
    void setDropTarget (int);
    juce::TextButton& headerAction() { return action; }
    juce::TextButton& visibilityAction() { return hide; }

    void paint (juce::Graphics&) override;
    void resized() override;

    void refresh(); // bank state, pads, favourite / mode text
    void updateLevels (const std::array<float, chop::kNumPads>& targets);

    std::function<void()> onChanged;
    std::function<void (const juce::MouseEvent&)> onDragOut;
    std::function<int (juce::Point<int>)> findDropTarget;
    std::function<void (int)> onHoverPad;

private:
    void showBankMenu();

    FlayrChopProcessor& proc;
    const int bank;
    juce::TextButton keyboardBank, action, hide, menu { "..." };
    std::vector<std::unique_ptr<PadCell>> cells;
};

class PadBanks : public juce::Component
{
public:
    explicit PadBanks (FlayrChopProcessor&);
    void paint (juce::Graphics&) override;
    enum class Layout { Single = 1, TwoBanks, Grid, AllBanks };
    int minimumHeightForWidth (int width) const;
    int getLayoutPreference() const { return (int) layout.getSelectedId(); }
    int getVisibilityPreference() const { return (int) chosen.to_ulong(); }
    void restorePreferences (int layoutId, int visibilityMask);
    void setDetached (int bank, bool detached);
    void refresh();
    void resized() override;
    int padAtScreen (juce::Point<int>) const;
    void setDropTarget (int);
    void updateLevels (const std::array<float, chop::kNumPads>&);

    std::function<void()> onChanged;
    std::function<void (int)> onOpenBank;
    std::function<void (const juce::MouseEvent&)> onDragOut;
    std::function<int (juce::Point<int>)> findDropTarget;
    std::function<void (int)> onHoverPad;

private:
    void chooseLayout();
    void toggleBank (int);
    void changed();
    bool showsBank (int) const;
    int visibleBankCount() const;
    int columnsForWidth (int width, int banks) const;

    FlayrChopProcessor& proc;
    std::array<std::unique_ptr<PadGrid>, chop::kNumBanks> grids;
    std::array<juce::TextButton, chop::kNumBanks> bankButtons;
    std::bitset<chop::kNumBanks> chosen, detached;
    int lastKeyboardBank = 0;
    juce::ComboBox layout;
};
} // namespace ui
