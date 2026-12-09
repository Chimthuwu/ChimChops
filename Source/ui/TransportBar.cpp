#include "TransportBar.h"
#include <ChimChopsAssets.h>

using namespace chop;

namespace ui
{
namespace
{
constexpr int edgePad = 14;
constexpr int logoWidth = 92;
}

TransportBar::TransportBar (FlayrChopProcessor& p) : proc (p)
{
    logo.setImage (juce::ImageCache::getFromMemory (ChimChopsAssets::chimchopslogo_png,
                                                  ChimChopsAssets::chimchopslogo_pngSize));
    logo.setTitle ("ChimiChop");
    logo.setInterceptsMouseClicks (false, false);
    addAndMakeVisible (logo);

    addAndMakeVisible (loadBtn);
    loadBtn.onClick = [this] { if (onLoad) onLoad(); };
    loadBtn.setTooltip ("Load a track (or drop one anywhere)");
    addAndMakeVisible (exportBtn);
    exportBtn.getProperties().set ("outline", true);
    exportBtn.onClick = [this] { if (onExport) onExport(); };
    exportBtn.setTooltip ("Export the track, its stems or a bank of slices");
    addAndMakeVisible (kitBtn);
    kitBtn.onClick = [this] { if (onKit) onKit(); };
    kitBtn.setTooltip ("Kits: save or load a pad layout, reset the MIDI note map");

    addAndMakeVisible (playBtn);
    playBtn.getProperties().set ("primary", true);
    playBtn.setClickingTogglesState (false);
    playBtn.setTooltip ("Play or stop the chopped result (space)");
    playBtn.onClick = [this] { if (onPlayToggle) onPlayToggle(); };

    addAndMakeVisible (fileLabel);
    fileLabel.setFont (font (textBody + 2.0f, true));
    fileLabel.setColour (juce::Label::textColourId, text);
    fileLabel.setJustificationType (juce::Justification::centredLeft);
    fileLabel.setMinimumHorizontalScale (0.75f);

    addAndMakeVisible (metaLabel);
    metaLabel.setFont (font (textMeta));
    metaLabel.setColour (juce::Label::textColourId, dim);
    metaLabel.setJustificationType (juce::Justification::centredLeft);
    metaLabel.setMinimumHorizontalScale (0.8f);

    addAndMakeVisible (statusLabel);
    statusLabel.setFont (font (textSmall));
    statusLabel.setColour (juce::Label::textColourId, dim);
    statusLabel.setJustificationType (juce::Justification::centredLeft);

    addAndMakeVisible (timeLabel);
    timeLabel.setFont (monoFont (15.0f, true));
    timeLabel.setColour (juce::Label::textColourId, text);
    timeLabel.setJustificationType (juce::Justification::centredLeft);

    addChildComponent (progressBar);
    progressBar.setColour (juce::ProgressBar::backgroundColourId, lineSoft);
    progressBar.setColour (juce::ProgressBar::foregroundColourId, proc.theme.accent());
    addChildComponent (cancelBtn);
    cancelBtn.getProperties().set ("danger", true);
    cancelBtn.onClick = [this] { if (onCancel) onCancel(); };

    addAndMakeVisible (gear);
    gear.onClick = [this] { if (onAppearance) onAppearance(); };
}

void TransportBar::refresh()
{
    const bool loaded = proc.hasSample();
    const juce::String name = (loaded || proc.isFileMissing()) ? proc.getFileName() : juce::String ("No track loaded");
    if (fileLabel.getText() != name)
        fileLabel.setText (name, juce::dontSendNotification);
    fileLabel.setColour (juce::Label::textColourId, loaded ? text : textMid);
    fileLabel.setTooltip (loaded ? proc.getSample()->file.getFullPathName() : juce::String ("Load a track, or drop one anywhere"));

    juce::String meta = "Drop a track, or press LOAD";
    if (const auto* s = proc.getSample())
    {
        juce::StringArray bits;
        bits.add (timeString (s->lengthSec()).upToLastOccurrenceOf (".", false, false));
        bits.add (juce::String (s->fileRate / 1000.0, 1) + " kHz");
        if (proc.numStems() > 0)
            bits.add (juce::String (proc.numStems()) + (proc.numStems() == 1 ? " stem" : " stems"));
        meta = bits.joinIntoString ("   ");
    }
    else if (proc.isFileMissing())
    {
        meta = "The project's file is missing: reload it";
    }
    if (metaLabel.getText() != meta)
        metaLabel.setText (meta, juce::dontSendNotification);

    const auto busy = proc.getBusy();
    const bool cancellable = busy == FlayrChopProcessor::Busy::Separating || busy == FlayrChopProcessor::Busy::Exporting;
    const bool working = busy != FlayrChopProcessor::Busy::None;
    progressValue = cancellable ? proc.getProgress() : -1.0;
    if (progressBar.isVisible() != working)
    {
        progressBar.setVisible (working);
        resized();
    }
    if (cancelBtn.isVisible() != cancellable)
    {
        cancelBtn.setVisible (cancellable);
        resized();
    }
    if (progressBar.isVisible())
        progressBar.repaint();

    if (statusLabel.getText() != proc.getStatus())
        statusLabel.setText (proc.getStatus(), juce::dontSendNotification);

    const bool playing = proc.isPlaying();
    playBtn.setButtonText (playing ? "STOP" : "PLAY");
    playBtn.setToggleState (playing, juce::dontSendNotification);
    exportBtn.setEnabled (proc.currentRender() != nullptr);
    loadBtn.setEnabled (busy != FlayrChopProcessor::Busy::Loading);
}

void TransportBar::updatePosition (double seconds, double length)
{
    const auto s = timeString (seconds) + " / " + timeString (length);
    if (timeLabel.getText() != s)
        timeLabel.setText (s, juce::dontSendNotification);
}

void TransportBar::resized()
{
    auto area = getLocalBounds().reduced (edgePad, 0);

    gear.setBounds (area.removeFromRight (28).withSizeKeepingCentre (28, 28));
    area.removeFromRight (10);
    exportBtn.setBounds (area.removeFromRight (94).withSizeKeepingCentre (94, 36));
    area.removeFromRight (14);

    const int detailsWidth = juce::jlimit (180, 290, getWidth() * 23 / 100);
    auto details = area.removeFromRight (detailsWidth).withSizeKeepingCentre (detailsWidth, 44);
    fileLabel.setBounds (details.removeFromTop (23));
    metaLabel.setBounds (details.removeFromTop (17));
    area.removeFromRight (14);
    kitBtn.setBounds (area.removeFromRight (48).withSizeKeepingCentre (48, 28));
    area.removeFromRight (6);
    loadBtn.setBounds (area.removeFromRight (64).withSizeKeepingCentre (64, 28));
    area.removeFromRight (10);
    detailsDividerX = area.getRight();
    area.removeFromRight (11);

    logo.setBounds (area.removeFromLeft (logoWidth).reduced (0, 2));
    logoDividerX = area.getX() + 3;
    area.removeFromLeft (16);
    playBtn.setBounds (area.removeFromLeft (106).withSizeKeepingCentre (106, 42));
    area.removeFromLeft (14);

    auto readout = area.withSizeKeepingCentre (area.getWidth(), 48);
    timeLabel.setBounds (readout.removeFromTop (23));
    auto statusRow = readout.removeFromTop (22);
    if (cancelBtn.isVisible())
    {
        cancelBtn.setBounds (statusRow.removeFromRight (60).reduced (0, 1));
        statusRow.removeFromRight (8);
    }
    statusLabel.setBounds (statusRow);
    if (progressBar.isVisible())
        progressBar.setBounds (statusRow.getX(), readout.getY(), statusRow.getWidth(), 3);
}

void GearButton::paintButton (juce::Graphics& g, bool over, bool down)
{
    const auto& theme = proc.theme;
    auto r = getLocalBounds().toFloat().reduced (0.5f);
    if (over || down)
    {
        g.setColour (theme.panel().brighter (down ? 0.12f : 0.06f));
        g.fillRoundedRectangle (r, 5.0f);
        g.setColour (down ? theme.accent() : theme.border());
        g.drawRoundedRectangle (r, 5.0f, 1.0f);
    }

    const auto c = getLocalBounds().toFloat().getCentre();
    const float R = 6.4f;
    g.setColour (over || down ? theme.accent() : textMid);
    g.drawEllipse (c.x - R * 0.48f, c.y - R * 0.48f, R * 0.96f, R * 0.96f, 1.5f);
    for (int i = 0; i < 8; ++i)
    {
        const float a = (float) i * juce::MathConstants<float>::twoPi / 8.0f;
        const float ca = std::cos (a), sa = std::sin (a);
        g.drawLine (c.x + ca * R * 0.74f, c.y + sa * R * 0.74f, c.x + ca * R, c.y + sa * R, 2.0f);
    }
    g.fillEllipse (c.x - 1.1f, c.y - 1.1f, 2.2f, 2.2f);
}

void TransportBar::paint (juce::Graphics& g)
{
    const auto& theme = proc.theme;
    const auto bounds = getLocalBounds().toFloat();
    g.setColour (theme.panel());
    g.fillRoundedRectangle (bounds, 10.0f);
    g.setColour (theme.borderSoft());
    g.drawRoundedRectangle (bounds.reduced (0.5f), 10.0f, 1.0f);

    // A lit top edge marks the instrument's header without filling it with colour.
    g.setColour (proc.theme.accent().withAlpha (0.35f));
    g.fillRoundedRectangle (bounds.reduced (16.0f, 0.0f).withHeight (1.5f), 0.75f);

    g.setColour (lineSoft);
    g.drawVerticalLine (logoDividerX, 12.0f, (float) getHeight() - 12.0f);
    g.drawVerticalLine (detailsDividerX, 12.0f, (float) getHeight() - 12.0f);
}
} // namespace ui
