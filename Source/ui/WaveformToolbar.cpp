#include "WaveformToolbar.h"

using namespace chop;

namespace ui
{
namespace
{
constexpr int captionW = 34;
constexpr int groupGap = 14;
}

WaveformToolbar::WaveformToolbar (FlayrChopProcessor& p) : proc (p)
{
    for (auto* b : { &zoomOutBtn, &zoomInBtn, &fitBtn, &nudgeLeftBtn, &nudgeRightBtn, &selectAllBtn,
                     &deleteBtn, &moreBtn, &snapBtn, &mixBtn, &stemsBtn })
        addAndMakeVisible (*b);

    zoomOutBtn.setTooltip ("Zoom out around the playhead");
    zoomInBtn.setTooltip ("Zoom in around the playhead");
    fitBtn.setTooltip ("Fit the whole track in the waveform");
    zoomOutBtn.onClick = [this] { if (onZoomOut) onZoomOut(); };
    zoomInBtn.onClick = [this] { if (onZoomIn) onZoomIn(); };
    fitBtn.onClick = [this] { if (onFit) onFit(); };

    nudgeLeftBtn.setTooltip ("Nudge selected cues earlier (shift: a 16th note; arrow keys work too)");
    nudgeRightBtn.setTooltip ("Nudge selected cues later (shift: a 16th note; arrow keys work too)");
    nudgeLeftBtn.setRepeatSpeed (350, 60);
    nudgeRightBtn.setRepeatSpeed (350, 60);
    nudgeLeftBtn.onClick = [this] { if (onNudgeLeft) onNudgeLeft(); };
    nudgeRightBtn.onClick = [this] { if (onNudgeRight) onNudgeRight(); };

    selectAllBtn.setTooltip ("Select every populated pad (Ctrl+A). Shift-click a pad to select the range from the last pad you clicked.");
    selectAllBtn.onClick = [this] { if (onSelectAll) onSelectAll(); };
    deleteBtn.setTooltip ("Delete the selected cues (backspace)");
    deleteBtn.getProperties().set ("danger", true);
    deleteBtn.onClick = [this] { if (onDelete) onDelete(); };

    moreBtn.setTooltip ("More clear actions");
    moreBtn.onClick = [this] {
        juce::PopupMenu m;
        m.addItem (1, "Clear this bank");
        m.addItem (2, "Clear all 4 banks");
        m.addItem (3, "Clear all, except favourites");
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&moreBtn), [this] (int r) {
            if (r > 0 && onClear)
                onClear (r - 1);
        });
    };

    snapBtn.setClickingTogglesState (true);
    snapBtn.setTooltip ("Moved cues snap to the nearest transient");
    snapBtn.onClick = [this] { if (onSnapChanged) onSnapChanged(); };

    mixBtn.setClickingTogglesState (true);
    stemsBtn.setClickingTogglesState (true);
    mixBtn.setRadioGroupId (0x4d495853);
    stemsBtn.setRadioGroupId (0x4d495853);
    mixBtn.setTooltip ("The whole track, one colourful waveform");
    stemsBtn.setTooltip ("One lane per separated stem, from its own audio");
    mixBtn.onClick = [this] { if (! mixBtn.getToggleState()) { mixBtn.setToggleState (true, juce::dontSendNotification); return; } if (onViewChanged) onViewChanged (false); };
    stemsBtn.onClick = [this] { if (! stemsBtn.getToggleState()) { stemsBtn.setToggleState (true, juce::dontSendNotification); return; } if (onViewChanged) onViewChanged (true); };
}

void WaveformToolbar::setSnap (bool on)
{
    snapBtn.setToggleState (on, juce::dontSendNotification);
}

void WaveformToolbar::setViewButtons (bool stemsAvailable, bool stemView)
{
    stemsBtn.setEnabled (stemsAvailable);
    mixBtn.setToggleState (! stemView, juce::dontSendNotification);
    stemsBtn.setToggleState (stemView, juce::dontSendNotification);
}

void WaveformToolbar::resized()
{
    auto r = getLocalBounds().reduced (4, 3);

    // VIEW: zoom out / fit / zoom in.
    viewCaption = r.removeFromLeft (captionW);
    zoomOutBtn.setBounds (r.removeFromLeft (24).reduced (0, 1));
    fitBtn.setBounds (r.removeFromLeft (34).reduced (1, 1));
    zoomInBtn.setBounds (r.removeFromLeft (24).reduced (0, 1));
    r.removeFromLeft (groupGap);

    // EDIT: nudge / select / delete, with the destructive clear actions in one overflow menu.
    editCaption = r.removeFromLeft (captionW);
    nudgeLeftBtn.setBounds (r.removeFromLeft (26).reduced (0, 1));
    nudgeRightBtn.setBounds (r.removeFromLeft (26).reduced (0, 1));
    r.removeFromLeft (4);
    selectAllBtn.setBounds (r.removeFromLeft (84).reduced (0, 1));
    deleteBtn.setBounds (r.removeFromLeft (62).reduced (0, 1));
    moreBtn.setBounds (r.removeFromLeft (28).reduced (2, 1));
    r.removeFromLeft (groupGap);

    // SNAP: its own toggle, not mixed in with the display modes.
    snapCaption = r.removeFromLeft (captionW + 4);
    snapBtn.setBounds (r.removeFromLeft (82).reduced (0, 1));

    // DISPLAY (right): the mix / stems waveform view.
    auto right = r.removeFromRight (40 + 6 + 54).reduced (0, 1);
    mixBtn.setBounds (right.removeFromLeft (40));
    right.removeFromLeft (6);
    stemsBtn.setBounds (right.removeFromLeft (54));
    displayCaption = { mixBtn.getX() - 58, 0, 52, getHeight() };
}

void WaveformToolbar::paint (juce::Graphics& g)
{
    g.setFont (font (textMicro, true));
    const auto caption = [&] (juce::Rectangle<int> area, const juce::String& label) {
        if (area.getWidth() <= 0)
            return;
        g.setColour (dim);
        g.drawText (label, area, juce::Justification::centredLeft, false);
    };
    caption (viewCaption, "VIEW");
    caption (editCaption, "EDIT");
    caption (snapCaption, "SNAP");
    caption (displayCaption, "DISPLAY");

    // Faint separators between the groups.
    g.setColour (lineSoft);
    g.drawVerticalLine (editCaption.getX() - 5, 7.0f, (float) getHeight() - 7.0f);
    g.drawVerticalLine (snapCaption.getX() - 5, 7.0f, (float) getHeight() - 7.0f);
    g.drawVerticalLine (displayCaption.getX() - 6, 7.0f, (float) getHeight() - 7.0f);
}
} // namespace ui
