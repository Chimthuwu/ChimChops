#include "WorkspacePanel.h"

using namespace chop;

namespace ui
{
WorkspacePanel::WorkspacePanel (FlayrChopProcessor& p, PadInspector& padPanel, GlobalPanel& globalPanel, StemMixer& stemMixer)
    : proc (p), pad (padPanel), global (globalPanel), stems (stemMixer)
{
    const char* names[] = { "PAD", "GLOBAL", "STEMS" };
    for (int i = 0; i < 3; ++i)
    {
        auto& b = tabs[(size_t) i];
        addAndMakeVisible (b);
        b.setButtonText (names[i]);
        b.setClickingTogglesState (true);
        b.setRadioGroupId (0x5757524b);
        b.getProperties().set ("workspacetab", true);
        b.onClick = [this, i] {
            setTab ((Tab) i);
            if (onTabChanged)
                onTabChanged();
        };
    }

    // The three sections are children here, so the workspace decides which one is on screen. Each
    // lives in its own viewport: a short window scrolls the section instead of clipping it.
    for (auto* v : { &padView, &globalView, &stemsView })
    {
        addChildComponent (*v);
        v->setScrollBarsShown (true, false);
        v->setScrollBarThickness (8);
        v->setColour (juce::ScrollBar::thumbColourId, proc.theme.border().brighter (0.25f));
        v->setColour (juce::ScrollBar::trackColourId, juce::Colours::transparentBlack);
    }
    padView.setViewedComponent (&pad, false);
    globalView.setViewedComponent (&global, false);
    stemsView.setViewedComponent (&stems, false);
    setTab (Tab::Pad);
}

void WorkspacePanel::setTab (Tab t)
{
    tab = t;
    tabs[(size_t) tab].setToggleState (true, juce::dontSendNotification);
    applyVisibility();
    resized();
    repaint();
}

void WorkspacePanel::applyVisibility()
{
    padView.setVisible (tab == Tab::Pad);
    globalView.setVisible (tab == Tab::Global);
    stemsView.setVisible (tab == Tab::Stems);
}

void WorkspacePanel::refresh()
{
    const int n = proc.numStems();
    tabs[2].setButtonText (n > 0 ? "STEMS " + juce::String (n) : juce::String ("STEMS"));
    applyVisibility();
    resized(); // the stem rack's natural height follows the stem count
}

void WorkspacePanel::resized()
{
    auto r = getLocalBounds().reduced (12, 10);
    tabArea = r.removeFromTop (30);
    r.removeFromTop (8);
    contentArea = r;

    auto bar = tabArea;
    const int tabW = juce::jlimit (62, 96, bar.getWidth() / 5);
    for (auto& b : tabs)
        b.setBounds (bar.removeFromLeft (tabW).reduced (0, 1));

    padView.setBounds (contentArea);
    globalView.setBounds (contentArea);
    stemsView.setBounds (contentArea);

    // The sections keep their natural height; the viewport only scrolls when the window is short.
    pad.setSize (padView.getMaximumVisibleWidth(), juce::jmax (padView.getHeight(), 246));
    global.setSize (globalView.getMaximumVisibleWidth(), juce::jmax (globalView.getHeight(), 252));
    stems.setSize (stemsView.getMaximumVisibleWidth(),
                   juce::jmax (stemsView.getHeight(), stems.preferredHeight (false)));
}

void WorkspacePanel::paint (juce::Graphics& g)
{
    // One surface for the whole workspace: the sections inside do not draw cards of their own.
    drawPanel (g, getLocalBounds(), 10.0f, false, &proc.theme);

    // A single hairline under the tab row, with the active tab marked in the accent colour.
    const float y = (float) tabArea.getBottom() + 3.0f;
    g.setColour (proc.theme.borderSoft());
    g.drawHorizontalLine ((int) y, (float) tabArea.getX(), (float) tabArea.getRight());

    const auto& active = tabs[(size_t) tab];
    if (active.getToggleState())
    {
        auto b = active.getBounds().toFloat();
        g.setColour (proc.theme.accent());
        g.fillRoundedRectangle (b.withY (y - 1.0f).withHeight (2.0f).reduced (2.0f, 0.0f), 1.0f);
    }
}
} // namespace ui
