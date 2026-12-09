#pragma once

#include "Theme.h"
#include "PluginProcessor.h"
#include "PadInspector.h"
#include "GlobalPanel.h"
#include "StemMixer.h"

namespace ui
{
// The contextual workspace: one large editing surface with PAD / GLOBAL / STEMS sections instead of
// three permanent narrow columns. It owns only navigation and layout; the sections keep their own
// controls, attachments and processor calls.
class WorkspacePanel : public juce::Component
{
public:
    enum class Tab { Pad, Global, Stems };

    WorkspacePanel (FlayrChopProcessor&, PadInspector&, GlobalPanel&, StemMixer&);

    void paint (juce::Graphics&) override;
    void resized() override;

    void setTab (Tab);
    Tab getTab() const noexcept { return tab; }
    void refresh(); // tab labels (stem count) and the active section

    std::function<void()> onTabChanged;

private:
    void applyVisibility();

    FlayrChopProcessor& proc;
    PadInspector& pad;
    GlobalPanel& global;
    StemMixer& stems;
    std::array<juce::TextButton, 3> tabs;
    // At small heights the contextual sections scroll instead of clipping their lower controls.
    juce::Viewport padView, globalView, stemsView;
    Tab tab = Tab::Pad;
    juce::Rectangle<int> tabArea, contentArea;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (WorkspacePanel)
};
} // namespace ui
