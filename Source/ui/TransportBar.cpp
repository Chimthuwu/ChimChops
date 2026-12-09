#include "TransportBar.h"

using namespace chop;

namespace ui
{
TransportBar::TransportBar (FlayrChopProcessor& p) : proc (p)
{
    addAndMakeVisible (loadBtn);
    loadBtn.onClick = [this] { if (onLoad) onLoad(); };
    loadBtn.setTooltip ("Load a track (or drop one anywhere)");
    addAndMakeVisible (exportBtn);
    exportBtn.onClick = [this] { if (onExport) onExport(); };
    exportBtn.setTooltip ("Export the track, its stems or a bank of slices");

    addAndMakeVisible (playBtn);
    playBtn.getProperties().set ("primary", true);
    playBtn.setClickingTogglesState (false);
    playBtn.onClick = [this] { if (onPlayToggle) onPlayToggle(); };

    addAndMakeVisible (fileLabel);
    fileLabel.setFont (font (textBody + 0.5f, true));
    fileLabel.setColour (juce::Label::textColourId, text);
    fileLabel.setJustificationType (juce::Justification::centredLeft);
    addAndMakeVisible (statusLabel);
    statusLabel.setFont (font (textSmall));
    statusLabel.setColour (juce::Label::textColourId, dim);
    statusLabel.setJustificationType (juce::Justification::centredRight);

    addAndMakeVisible (timeLabel);
    timeLabel.setFont (monoFont (12.0f, true));
    timeLabel.setColour (juce::Label::textColourId, textMid);
    timeLabel.setJustificationType (juce::Justification::centredLeft);

    addChildComponent (progressBar);
    progressBar.setColour (juce::ProgressBar::backgroundColourId, lineSoft);
    progressBar.setColour (juce::ProgressBar::foregroundColourId, accent);
    addChildComponent (cancelBtn);
    cancelBtn.getProperties().set ("danger", true);
    cancelBtn.onClick = [this] { if (onCancel) onCancel(); };
}

void TransportBar::refresh()
{
    const juce::String name = proc.hasSample() || proc.isFileMissing() ? proc.getFileName() : "FLAYR CHOP";
    if (fileLabel.getText() != name)
        fileLabel.setText (name, juce::dontSendNotification);
    fileLabel.setTooltip (proc.hasSample() ? proc.getSample()->file.getFullPathName() : juce::String());

    const auto busy = proc.getBusy();
    const bool separating = busy == FlayrChopProcessor::Busy::Separating;
    const bool working = busy != FlayrChopProcessor::Busy::None;
    progressValue = separating ? proc.getProgress() : -1.0;
    if (progressBar.isVisible() != working)
    {
        progressBar.setVisible (working);
        resized();
    }
    if (cancelBtn.isVisible() != separating)
    {
        cancelBtn.setVisible (separating);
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

void TransportBar::setCompact (bool shouldBeCompact)
{
    if (compact == shouldBeCompact)
        return;
    compact = shouldBeCompact;
    statusLabel.setVisible (! compact);
    resized();
}

void TransportBar::resized()
{
    auto left = getLocalBounds().reduced (0, 2);
    left.removeFromLeft (132); // wordmark
    playBtn.setBounds (left.removeFromLeft (66).reduced (0, 4));
    left.removeFromLeft (8);
    timeLabel.setBounds (left.removeFromLeft (112));

    auto right = getLocalBounds().reduced (0, 2);
    exportBtn.setBounds (right.removeFromRight (76).reduced (0, 4));
    right.removeFromRight (6);
    loadBtn.setBounds (right.removeFromRight (64).reduced (0, 4));

    if (cancelBtn.isVisible())
    {
        right.removeFromRight (8);
        cancelBtn.setBounds (right.removeFromRight (62).reduced (0, 5));
        right.removeFromRight (6);
        progressBar.setBounds (right.removeFromRight (110).withSizeKeepingCentre (110, 4));
    }
    else if (progressBar.isVisible())
    {
        right.removeFromRight (6);
        progressBar.setBounds (right.removeFromRight (130).withSizeKeepingCentre (130, 4));
    }

    if (! compact)
    {
        right.removeFromRight (10);
        statusLabel.setBounds (right.removeFromRight (juce::jmin (220, right.getWidth())));
    }
    // right is the area left of the LOAD/EXPORT cluster, so its getX() is still the component's
    // left edge. Use its right edge for the available space; at very narrow widths hide the name
    // instead of letting it collide with the transport controls.
    const int fileRight = juce::jmax (left.getX(), right.getRight() - 10);
    const bool showFile = fileRight - left.getX() >= 100;
    fileLabel.setVisible (showFile);
    if (showFile)
        fileLabel.setBounds (left.withRight (fileRight));
}

void TransportBar::paint (juce::Graphics& g)
{
    g.setColour (surface);
    g.fillRoundedRectangle (getLocalBounds().toFloat(), 8.0f);
    g.setColour (lineSoft);
    g.drawRoundedRectangle (getLocalBounds().toFloat().reduced (0.5f), 8.0f, 1.0f);

    // Wordmark with a small instrument mark.
    auto r = getLocalBounds().reduced (14, 0);
    const float cy = (float) getHeight() * 0.5f;
    g.setColour (accent);
    g.fillRoundedRectangle (juce::Rectangle<float> (14.0f, cy - 5.0f, 3.0f, 10.0f), 1.5f);
    g.fillRoundedRectangle (juce::Rectangle<float> (19.0f, cy - 2.0f, 3.0f, 7.0f), 1.5f);
    g.fillRoundedRectangle (juce::Rectangle<float> (24.0f, cy - 8.0f, 3.0f, 13.0f), 1.5f);

    g.setFont (font (12.5f, true));
    g.setColour (text);
    g.drawText ("FLAYR", 34, 0, 46, getHeight(), juce::Justification::centredLeft, false);
    g.setColour (textMid);
    g.drawText ("CHOP", 76, 0, 46, getHeight(), juce::Justification::centredLeft, false);
}
} // namespace ui
