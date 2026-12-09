#include "WorkspacePanel.h"

using namespace chop;

namespace ui
{
namespace
{
constexpr int tabHeight = 28, tabSpacing = 7, sectionSpacing = 8;
constexpr int globalMinHeight = 252;

int inspectorWidth (int width) { return juce::jlimit (330, 478, width * 35 / 100); }
int dockWidth (int width) { return juce::jlimit (342, 580, width * 39 / 100); }
} // namespace

WorkspacePanel::WorkspacePanel (FlayrChopProcessor& p, PadBanks& padBanks, PadInspector& padPanel,
                                GlobalPanel& globalPanel, StemMixer& stemMixer)
    : proc (p), banks (padBanks), pad (padPanel), global (globalPanel), stems (stemMixer), dock (p, true)
{
    const char* names[] = { "PAD", "GLOBAL", "STEMS" };
    for (int i = 0; i < 3; ++i)
    {
        auto& b = tabs[(size_t) i];
        addAndMakeVisible (b);
        b.setButtonText (names[i]);
        b.getProperties().set ("workspacetab", true);
        b.onClick = [this, i] {
            setTab ((Tab) i);
            if (onTabChanged)
                onTabChanged();
        };
    }

    for (auto* section : std::initializer_list<juce::Component*> { &banks, &pad, &global, &stems, &dock })
        addChildComponent (*section);
    setTab (Tab::Pad);
}

void WorkspacePanel::setTab (Tab t)
{
    tab = t;
    for (size_t i = 0; i < tabs.size(); ++i)
        tabs[i].setToggleState (i == (size_t) tab, juce::dontSendNotification);
    applyVisibility();
    resized();
    repaint();
}

void WorkspacePanel::applyVisibility()
{
    banks.setVisible (tab == Tab::Pad);
    pad.setVisible (tab == Tab::Pad);
    dock.setVisible (tab == Tab::Global);
    global.setVisible (tab == Tab::Global);
    stems.setVisible (tab == Tab::Stems);
}

void WorkspacePanel::refresh()
{
    const int n = proc.numStems();
    tabs[2].setButtonText (n > 0 ? "STEMS " + juce::String (n) : juce::String ("STEMS"));
    dock.refresh();
    resized();
}

int WorkspacePanel::minimumHeightForWidth (int width) const
{
    constexpr int header = tabHeight + tabSpacing;
    if (tab == Tab::Pad)
    {
        const int side = inspectorWidth (width);
        return header + juce::jmax (PadInspector::minimumHeightForWidth (side),
                                    banks.minimumHeightForWidth (width - side - sectionSpacing));
    }
    if (tab == Tab::Global)
        return header + juce::jmax (globalMinHeight, dock.preferredHeight (dockWidth (width)));
    return header + stems.preferredHeight (width);
}

void WorkspacePanel::resized()
{
    auto r = getLocalBounds();
    tabArea = r.removeFromTop (tabHeight);
    r.removeFromTop (tabSpacing);
    contentArea = r;

    auto bar = tabArea;
    const int tabW = juce::jlimit (62, 96, bar.getWidth() / 5);
    for (auto& b : tabs)
        b.setBounds (bar.removeFromLeft (tabW).reduced (0, 1));

    if (tab == Tab::Pad)
    {
        pad.setBounds (r.removeFromRight (inspectorWidth (r.getWidth())));
        r.removeFromRight (sectionSpacing);
        banks.setBounds (r);
    }
    else if (tab == Tab::Global)
    {
        const auto side = r.removeFromRight (dockWidth (r.getWidth()));
        r.removeFromRight (sectionSpacing);
        global.setBounds (r);
        dock.setBounds (side.withHeight (dock.preferredHeight (side.getWidth())));
    }
    else
        stems.setBounds (r);
}

void WorkspacePanel::paint (juce::Graphics& g)
{
    g.fillAll (proc.theme.panel());
    g.setColour (proc.theme.borderSoft());
    if (tab == Tab::Pad || tab == Tab::Global)
    {
        const auto x = (tab == Tab::Pad ? pad.getX() : dock.getX()) - 4;
        g.drawVerticalLine (x, (float) contentArea.getY(), (float) contentArea.getBottom());
    }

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
