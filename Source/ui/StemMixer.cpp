#include "StemMixer.h"

using namespace chop;

namespace ui
{
namespace
{
constexpr int kHeaderHeight = 18;
constexpr int kNameHeight = 16;
constexpr int kBottomHeight = 26;
constexpr int kMeterWidth = 64;
constexpr int kChannelMinWidth = 160;
constexpr int kStripButtonWidth = 28;
constexpr int kTitleWidth = 84;

int faderHeightFor (int cellHeight) { return juce::jlimit (26, 40, cellHeight / 5); }

int channelColumns (int n, int width, bool compact)
{
    // The docked mixer is a deliberate grid: one or two channels side by side, never a lone
    // straggler on the last row (four stems are 2x2).
    if (compact)
        return n <= 2 ? juce::jmax (1, n) : 2;
    return juce::jlimit (1, n, juce::jmax (1, (width - 24) / kChannelMinWidth));
}

juce::String dbText (float percent)
{
    if (percent <= 0.01f)
        return "-inf dB";
    const float db = 20.0f * std::log10 (percent / 100.0f);
    return (std::abs (db) < 0.05f ? juce::String ("0.0") : juce::String (db, 1)) + " dB";
}
} // namespace

StemMixer::StemMixer (FlayrChopProcessor& p, bool docked) : proc (p), compact (docked)
{
    addAndMakeVisible (separateBtn);
    separateBtn.onClick = [this] {
        proc.separateStems();
        refresh();
    };
    separateBtn.setTooltip ("Split into vocals, drums, bass and more on this computer. Nothing is uploaded.");

    addAndMakeVisible (removeBtn);
    removeBtn.setTooltip ("Remove the stems for this track");
    removeBtn.getProperties().set ("danger", true);
    removeBtn.onClick = [this] {
        proc.removeStems();
        refresh();
    };

    addAndMakeVisible (expandBtn);
    expandBtn.setTooltip ("Show larger channel previews");
    expandBtn.onClick = [this] {
        expanded = ! expanded;
        expandBtn.setButtonText (expanded ? "LESS" : "MORE");
        if (onHeightChanged)
            onHeightChanged();
        resized();
        repaint();
    };

    for (int i = 0; i < kMaxStems; ++i)
    {
        auto& st = strips[(size_t) i];
        addChildComponent (st.level);
        st.level.setRange (0.0, 100.0, 0.1);
        st.level.setValue (100.0, juce::dontSendNotification);
        st.level.setTooltip ("Stem level (0 to 100%)");
        st.level.getProperties().set ("unity", 100.0);
        st.level.onValueChange = [this, i] { repaint (strips[(size_t) i].cell); };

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
    st.cell = st.preview = st.readout = {};
}

void StemMixer::refresh()
{
    const auto& names = proc.getStemNames();
    const int n = juce::jmin (names.size(), (int) kMaxStems);

    for (int i = 0; i < kMaxStems; ++i)
    {
        auto& st = strips[(size_t) i];
        const bool on = i < n;
        if (on)
        {
            attachStrip (i);
            const auto c = proc.theme.stemColour (names[i], i);
            st.level.setTitle (names[i] + " level");
            st.mute.setTitle ("Mute " + names[i]);
            st.solo.setTitle ("Solo " + names[i]);
            st.level.setColour (juce::Slider::trackColourId, c);
            st.level.getProperties().set ("colour", (juce::int64) c.getARGB());
            st.mute.getProperties().set ("colour", (juce::int64) c.getARGB());
            st.mute.setColour (juce::TextButton::textColourOnId, c);
            st.solo.getProperties().set ("colour", (juce::int64) warn.getARGB());
            st.solo.setColour (juce::TextButton::textColourOnId, warn);
            st.level.setVisible (true);
            st.mute.setVisible (true);
            st.solo.setVisible (true);
        }
        else
        {
            detachStrip (i);
            st.level.setVisible (false);
            st.mute.setVisible (false);
            st.solo.setVisible (false);
        }
    }

    const bool hasStems = n > 0;
    const bool idle = proc.getBusy() == FlayrChopProcessor::Busy::None;
    removeBtn.setVisible (hasStems);
    removeBtn.setEnabled (hasStems && idle);
    separateBtn.setVisible (! hasStems && proc.getBusy() != FlayrChopProcessor::Busy::Separating);
    separateBtn.setEnabled (proc.hasSample() && idle);
    expandBtn.setVisible (hasStems && ! compact);
    expandBtn.setButtonText (expanded ? "LESS" : "MORE");

    resized();
    repaint();
}

int StemMixer::preferredHeight (int width) const
{
    const int n = juce::jmin (proc.numStems(), (int) kMaxStems);
    if (n == 0)
        return compact ? 34 : 42;

    const int rowHeight = expanded ? 108 : (compact ? 104 : 86);
    const int cols = channelColumns (n, width, compact);
    const int rows = (n + cols - 1) / cols;
    return 12 + kHeaderHeight + rows * rowHeight;
}

int StemMixer::channelAt (juce::Point<float> p) const
{
    const int n = juce::jmin (proc.numStems(), (int) kMaxStems);
    for (int i = 0; i < n; ++i)
        if (strips[(size_t) i].cell.contains (p.toInt()))
            return i;
    return -1;
}

void StemMixer::mouseMove (const juce::MouseEvent& e)
{
    const int h = channelAt (e.position);
    if (h != hovered)
    {
        hovered = h;
        repaint();
    }
}

void StemMixer::mouseExit (const juce::MouseEvent&)
{
    if (hovered >= 0)
    {
        hovered = -1;
        repaint();
    }
}

void StemMixer::resized()
{
    auto r = getLocalBounds().reduced (12, 6);
    headerArea = r.removeFromTop (kHeaderHeight);
    bodyArea = r;

    const int n = juce::jmin (proc.numStems(), (int) kMaxStems);

    auto header = headerArea;
    if (expandBtn.isVisible())
        expandBtn.setBounds (header.removeFromRight (46).reduced (0, 1));
    if (removeBtn.isVisible())
        removeBtn.setBounds (header.removeFromRight (62).reduced (0, 1).translated (-4, 0));
    if (n == 0)
    {
        header.removeFromLeft (kTitleWidth); // the painted "STEM MIX" title sits first
        const int w = juce::jmin (150, juce::jmax (0, header.getWidth() - 60));
        if (w > 0)
            separateBtn.setBounds (header.removeFromLeft (w).reduced (0, 1));
        return;
    }

    const int cols = channelColumns (n, getWidth(), compact);
    const int rows = (n + cols - 1) / cols;
    const int cellW = bodyArea.getWidth() / cols;
    const int cellH = bodyArea.getHeight() / rows;

    for (int i = 0; i < n; ++i)
    {
        auto& st = strips[(size_t) i];
        const int col = i % cols, row = i / cols;
        auto cell = juce::Rectangle<int> (bodyArea.getX() + col * cellW, bodyArea.getY() + row * cellH, cellW, cellH);
        st.cell = cell.reduced (5, 2);

        auto c = st.cell;
        c.removeFromTop (kNameHeight);
        auto bottom = c.removeFromBottom (kBottomHeight);
        auto fader = c.removeFromBottom (faderHeightFor (st.cell.getHeight()));
        st.preview = c.reduced (0, 2);
        st.readout = bottom.removeFromLeft (juce::jmin (kMeterWidth, bottom.getWidth() / 2));
        st.solo.setBounds (bottom.removeFromRight (kStripButtonWidth).reduced (1, 1));
        st.mute.setBounds (bottom.removeFromRight (kStripButtonWidth).reduced (1, 1));
        st.level.setBounds (fader.reduced (1, 0));
    }
}

void StemMixer::paintChannel (juce::Graphics& g, int index)
{
    auto& st = strips[(size_t) index];
    if (st.cell.isEmpty())
        return;

    const auto& theme = proc.theme;
    const auto& names = proc.getStemNames();
    if (index >= names.size())
        return;
    const auto base = theme.stemColour (names[index], index);
    const bool muted = proc.apvts.getRawParameterValue (FlayrChopProcessor::stemMuteId (index))->load() > 0.5f;
    const bool solo = proc.apvts.getRawParameterValue (FlayrChopProcessor::stemSoloId (index))->load() > 0.5f;
    const bool hot = hovered == index || solo;
    const float alpha = muted ? 0.45f : 1.0f;

    if (hot)
    {
        g.setColour (theme.panel().brighter (0.06f).withAlpha (0.9f));
        g.fillRoundedRectangle (st.cell.toFloat(), 5.0f);
    }

    // Channel identity marker down the left edge, lit while the channel is soloed.
    const auto marker = juce::Rectangle<float> ((float) st.cell.getX(), (float) st.cell.getY() + 2.0f, 2.0f,
                                                (float) st.cell.getHeight() - 4.0f);
    if (solo && theme.glow() > 0.01f)
    {
        g.setColour (base.withAlpha (0.25f * theme.glow()));
        g.fillRoundedRectangle (marker.expanded (3.0f, 0.0f), 2.0f);
    }
    g.setColour (base.withAlpha (muted ? 0.35f : 0.95f));
    g.fillRoundedRectangle (marker, 1.0f);

    // Name.
    g.setColour (muted ? dim : base);
    g.setFont (font (11.5f, true));
    g.drawText (names[index].toUpperCase(),
                juce::Rectangle<int> (st.cell.getX() + 8, st.cell.getY(), st.cell.getWidth() - 8, kNameHeight),
                juce::Justification::centredLeft, false);

    // Static waveform preview from the stem's own envelope: real audio, not a decoration.
    if (! st.preview.isEmpty())
    {
        const auto r = st.preview.toFloat();
        g.setColour (surfaceSunken.withAlpha (0.85f));
        g.fillRoundedRectangle (r, 3.0f);

        const auto* src = proc.getSource();
        const auto* env = src != nullptr && index < (int) src->stemEnvelopes.size()
                              ? &src->stemEnvelopes[(size_t) index] : nullptr;
        const int nb = env != nullptr ? (int) env->mx.size() : 0;
        if (nb > 0 && r.getWidth() > 1.0f)
        {
            const auto* sample = proc.getSample();
            const float gain = sample != nullptr ? waveformDisplayGain (sample->overview.mn, sample->overview.mx) : 1.0f;
            const float mid = r.getCentreY(), amp = r.getHeight() * 0.44f * gain;
            for (int x = 0; x < (int) r.getWidth(); ++x)
            {
                const int b0 = juce::jlimit (0, nb - 1, x * nb / (int) r.getWidth());
                const int b1 = juce::jlimit (b0 + 1, nb, (x + 1) * nb / (int) r.getWidth());
                float mn = 0.0f, mx = 0.0f;
                for (int k = b0; k < b1; ++k)
                {
                    mn = juce::jmin (mn, env->mn[(size_t) k]);
                    mx = juce::jmax (mx, env->mx[(size_t) k]);
                }
                const float t = (float) x / juce::jmax (1.0f, r.getWidth() - 1.0f);
                auto c = base.interpolatedWith (theme.waveformAt (t), 0.25f);
                g.setColour (c.withAlpha ((solo ? 0.95f : 0.75f) * (muted ? 0.35f : 1.0f)));
                g.fillRect (r.getX() + (float) x, mid - mx * amp, 1.0f, juce::jmax (1.0f, (mx - mn) * amp));
            }
        }
        g.setColour (theme.borderSoft());
        g.drawRoundedRectangle (r, 3.0f, 1.0f);
    }

    // dB readout, derived from the linear percentage parameter (never a UI-only value).
    g.setColour (muted ? dim : (st.level.isMouseOverOrDragging() ? text : textMid).withMultipliedAlpha (alpha));
    g.setFont (monoFont (11.0f));
    g.drawText (dbText ((float) st.level.getValue()), st.readout.withTrimmedLeft (5), juce::Justification::centredLeft,
                false);
}

void StemMixer::paint (juce::Graphics& g)
{
    // The workspace provides the surface; the mixer draws its channel rack on it.
    g.setColour (dim);
    g.setFont (font (textCaption, true));
    const int n = juce::jmin (proc.numStems(), (int) kMaxStems);
    const auto title = n > 0 ? "STEM MIX  " + juce::String (n) : juce::String ("STEM MIX");
    g.drawText (title, headerArea.getX(), headerArea.getY(), 90, kHeaderHeight,
                juce::Justification::centredLeft, false);

    if (n == 0)
    {
        auto hintArea = headerArea.withTrimmedLeft (kTitleWidth + (separateBtn.isVisible() ? separateBtn.getWidth() + 12 : 12));
        juce::String hint;
        if (proc.getBusy() == FlayrChopProcessor::Busy::Separating)
            hint = "Separating stems...";
        else if (! proc.hasSample())
            hint = "Load a track to separate stems.";
        else
            hint = "Split the track into vocals, drums, bass and more - locally.";

        g.setColour (dim.withAlpha (0.75f));
        g.setFont (font (9.5f));
        g.drawText (hint, hintArea.withHeight (kHeaderHeight), juce::Justification::centredLeft, true);
        return;
    }

    const int cols = channelColumns (n, getWidth(), compact);
    for (int i = 0; i < n; ++i)
    {
        paintChannel (g, i);
        const auto cell = strips[(size_t) i].cell;
        if (i % cols > 0)
        {
            g.setColour (proc.theme.borderSoft());
            g.drawVerticalLine (cell.getX() - 5, (float) cell.getY() + 3.0f, (float) cell.getBottom() - 3.0f);
        }
    }
}
} // namespace ui
