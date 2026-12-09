#include "StemMixer.h"

using namespace chop;

namespace ui
{
namespace
{
constexpr int kTitleWidth = 46;
constexpr int kRemoveWidth = 58;
constexpr int kSeparateWidth = 150;
constexpr int kStripButtonWidth = 22;
constexpr int kStripNameMin = 38;
constexpr int kStripNameMax = 58;
} // namespace

StemMixer::StemMixer (FlayrChopProcessor& p) : proc (p)
{
    addAndMakeVisible (title);
    title.setText ("STEMS", juce::dontSendNotification);
    title.setFont (font (textCaption, true));
    title.setColour (juce::Label::textColourId, dim);

    addAndMakeVisible (separateBtn);
    separateBtn.onClick = [this] {
        proc.separateStems();
        refresh(); // immediately reflect Busy::Separating, then follow the processor's notifications
    };
    separateBtn.setTooltip ("Split into vocals, drums, bass and more on this computer. Nothing is uploaded.");

    addAndMakeVisible (removeBtn);
    removeBtn.setTooltip ("Remove the stems for this track");
    removeBtn.getProperties().set ("danger", true);
    removeBtn.onClick = [this] {
        proc.removeStems();
        refresh(); // drop attachments and old strip contents even before the change message arrives
    };

    for (int i = 0; i < kMaxStems; ++i)
    {
        auto& st = strips[(size_t) i];
        addChildComponent (st.name);
        st.name.setFont (font (textSmall, true));
        st.name.setColour (juce::Label::textColourId, text);
        st.name.setJustificationType (juce::Justification::centredLeft);

        addChildComponent (st.level);
        st.level.setRange (0.0, 100.0, 0.1);
        st.level.setValue (100.0, juce::dontSendNotification);
        st.level.setTooltip ("Stem level");

        addChildComponent (st.mute);
        st.mute.setClickingTogglesState (true);
        st.mute.setTooltip ("Mute this stem");
        addChildComponent (st.solo);
        st.solo.setClickingTogglesState (true);
        st.solo.setTooltip ("Solo this stem");

        // Attachments are created by refresh() only for stems the processor actually has. Hidden
        // channels therefore never keep a previous track's exported controls alive.
    }
}

void StemMixer::attachStrip (int index)
{
    auto& st = strips[(size_t) index];
    if (st.levelAtt == nullptr)
        st.levelAtt = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (
            proc.apvts, FlayrChopProcessor::stemLevelId (index), st.level);
    if (st.muteAtt == nullptr)
        st.muteAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (
            proc.apvts, FlayrChopProcessor::stemMuteId (index), st.mute);
    if (st.soloAtt == nullptr)
        st.soloAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (
            proc.apvts, FlayrChopProcessor::stemSoloId (index), st.solo);
}

void StemMixer::detachStrip (int index)
{
    auto& st = strips[(size_t) index];
    st.levelAtt.reset();
    st.muteAtt.reset();
    st.soloAtt.reset();

    // UI-only reset after releasing the attachments. The parameters themselves (and any host
    // automation writing them) are deliberately untouched and can be re-attached for a new set of
    // stems without changing the project state.
    st.level.setValue (100.0, juce::dontSendNotification);
    st.mute.setToggleState (false, juce::dontSendNotification);
    st.solo.setToggleState (false, juce::dontSendNotification);
    st.name.setText ({}, juce::dontSendNotification);
}

void StemMixer::refresh()
{
    // Always use the processor's real stem list. The editor forwards the processor's change
    // notifications here through refreshAll(), and also calls this after the two actions below.
    const auto& names = proc.getStemNames();
    const int n = juce::jmin (names.size(), (int) kMaxStems);

    for (int i = 0; i < kMaxStems; ++i)
    {
        auto& st = strips[(size_t) i];
        const bool on = i < n;
        if (on)
        {
            attachStrip (i);
            const auto c = stemColour (names[i], i);
            st.name.setText (names[i].toUpperCase(), juce::dontSendNotification);
            st.name.setColour (juce::Label::textColourId, c);
            st.level.setColour (juce::Slider::trackColourId, c);
            st.mute.setColour (juce::TextButton::textColourOnId, c);
            st.solo.setColour (juce::TextButton::textColourOnId, warn);
        }
        else
        {
            detachStrip (i);
        }

        for (juce::Component* c : { (juce::Component*) &st.name, (juce::Component*) &st.level,
                                    (juce::Component*) &st.mute, (juce::Component*) &st.solo })
            c->setVisible (on);
    }

    const bool hasStems = n > 0;
    const bool idle = proc.getBusy() == FlayrChopProcessor::Busy::None;
    removeBtn.setVisible (hasStems);
    removeBtn.setEnabled (hasStems && idle);
    separateBtn.setVisible (! hasStems && proc.getBusy() != FlayrChopProcessor::Busy::Separating);
    separateBtn.setEnabled (proc.hasSample() && idle);

    resized();
    repaint();
}

void StemMixer::resized()
{
    auto a = getLocalBounds().reduced (12, 5);
    title.setBounds (a.removeFromLeft (kTitleWidth));

    const int n = juce::jmin (proc.numStems(), (int) kMaxStems);
    if (n == 0)
    {
        const int w = juce::jmin (kSeparateWidth, a.getWidth());
        if (w > 0)
            separateBtn.setBounds (a.removeFromLeft (w).reduced (0, 3));
        return;
    }

    const int removeW = juce::jmin (kRemoveWidth, juce::jmax (44, a.getWidth() / 10));
    removeBtn.setBounds (a.removeFromRight (removeW).reduced (0, 4));
    a.removeFromRight (5);

    // One row at every supported width: the name gives up space first, then the level slider gets
    // the remainder. The strip stays usable at the 1000 px minimum even with all six stems.
    const int w = a.getWidth() / n;
    for (int i = 0; i < n; ++i)
    {
        auto c = a.removeFromLeft (w).reduced (3, 0);
        auto& st = strips[(size_t) i];
        const int nameW = juce::jlimit (kStripNameMin, kStripNameMax, c.getWidth() / 3);
        st.name.setBounds (c.removeFromLeft (nameW));
        st.solo.setBounds (c.removeFromRight (kStripButtonWidth).reduced (0, 4));
        // Keep the full button width: the shared button padding otherwise leaves only ~6 px for
        // "M", which JUCE renders as an ellipsis at the compact width.
        st.mute.setBounds (c.removeFromRight (kStripButtonWidth).reduced (0, 4));
        st.level.setBounds (c.reduced (4, 0));
    }
}

void StemMixer::paint (juce::Graphics& g)
{
    drawPanel (g, getLocalBounds(), 8.0f);
    if (proc.numStems() > 0)
        return;

    auto hintArea = getLocalBounds().reduced (12, 0);
    const int after = (separateBtn.isVisible() ? separateBtn.getRight() : title.getRight()) + 10;
    hintArea.setLeft (juce::jmin (hintArea.getRight(), after));

    juce::String hint;
    if (proc.getBusy() == FlayrChopProcessor::Busy::Separating)
        hint = "Separating stems...";
    else if (! proc.hasSample())
        hint = "Load a track to separate stems.";
    else
        hint = "Split the track into vocals, drums, bass and more - locally.";

    g.setColour (dim.withAlpha (0.75f));
    g.setFont (font (9.5f));
    g.drawText (hint, hintArea, juce::Justification::centredLeft, true);
}
} // namespace ui
