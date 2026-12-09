#include "AppearancePanel.h"

namespace ui
{
AppearancePanel::AppearancePanel (FlayrChopProcessor& p) : proc (p)
{
    addChildComponent (audioBtn);
    audioBtn.setVisible (static_cast<bool> (FlayrChopProcessor::showAudioSettings));
    audioBtn.setTooltip ("Choose the audio output, sample rate, buffer size and MIDI inputs");
    audioBtn.onClick = [] {
        if (FlayrChopProcessor::showAudioSettings)
            FlayrChopProcessor::showAudioSettings();
    };
    const auto configure = [this] (juce::Slider& s, double lo, double hi, const char* tip, float value)
    {
        s.setRange (lo, hi, 1.0);
        s.setValue (value, juce::dontSendNotification);
        s.setTooltip (tip);
        s.onValueChange = [this] { apply(); };
        addAndMakeVisible (s);
    };

    configure (hue, ThemeSettings::hueMin, ThemeSettings::hueMax,
               "Rotate the accent palette, the stem colours and the waveform", 0.0f);
    configure (saturation, ThemeSettings::saturationMin, ThemeSettings::saturationMax,
               "Colour intensity: the upper end is vivid neon", 100.0f);
    configure (contrast, ThemeSettings::contrastMin, ThemeSettings::contrastMax,
               "Separate surfaces, borders and foreground elements", 100.0f);
    configure (glow, ThemeSettings::glowMin, ThemeSettings::glowMax,
               "Highlight intensity on the waveform, active controls and selection", 35.0f);

    for (auto* b : { &flayrBtn, &ultraBtn, &cyberBtn })
    {
        addAndMakeVisible (*b);
        b->setClickingTogglesState (false);
    }
    flayrBtn.setTooltip ("The original cyan/seafoam identity");
    ultraBtn.setTooltip ("Violet and blue, cooler than the stock palette");
    cyberBtn.setTooltip ("Magenta and cyan, the loudest end of the palette");

    flayrBtn.onClick = [this] { setPreset ({ 0.0f, 100.0f, 100.0f, 35.0f }); };
    // Hue is a rotation from the stock cyan (~168 degrees), so these land on violet and magenta.
    ultraBtn.onClick = [this] { setPreset ({ 100.0f, 122.0f, 108.0f, 52.0f }); };
    cyberBtn.onClick = [this] { setPreset ({ 142.0f, 145.0f, 116.0f, 72.0f }); };

    addAndMakeVisible (resetBtn);
    resetBtn.setTooltip ("Back to the stock appearance");
    resetBtn.onClick = [this] {
        multicolourBtn.setToggleState (true, juce::dontSendNotification);
        setPreset ({});
    };

    addAndMakeVisible (multicolourBtn);
    multicolourBtn.setClickingTogglesState (true);
    multicolourBtn.setTooltip ("Colour the waveform with the full cyan-to-pink gradient (off: calm cyan/teal)");
    multicolourBtn.onClick = [this] { apply(); };

    addAndMakeVisible (closeBtn);
    closeBtn.setTooltip ("Close");
    closeBtn.onClick = [this] {
        setVisible (false);
        if (onDismissed) onDismissed();
    };

    refreshFromTheme();
    setVisible (false);
}

void AppearancePanel::setPanelVisible (bool shouldBeVisible)
{
    if (shouldBeVisible)
        refreshFromTheme();
    setVisible (shouldBeVisible);
}

void AppearancePanel::refreshFromTheme()
{
    const juce::ScopedValueSetter<bool> guard (updating, true);
    const auto s = proc.theme.getSettings();
    hue.setValue (s.hue, juce::dontSendNotification);
    saturation.setValue (s.saturation, juce::dontSendNotification);
    contrast.setValue (s.contrast, juce::dontSendNotification);
    glow.setValue (s.glow, juce::dontSendNotification);
    multicolourBtn.setToggleState (s.multicolour, juce::dontSendNotification);

    const auto acc = proc.theme.accent();
    for (auto* s2 : { &hue, &saturation, &contrast, &glow })
    {
        s2->setColour (juce::Slider::trackColourId, acc);
        s2->setColour (juce::Slider::backgroundColourId, proc.theme.border());
    }
    repaint();
}

void AppearancePanel::setPreset (ThemeSettings s)
{
    const juce::ScopedValueSetter<bool> guard (updating, true);
    hue.setValue (s.hue, juce::dontSendNotification);
    saturation.setValue (s.saturation, juce::dontSendNotification);
    contrast.setValue (s.contrast, juce::dontSendNotification);
    glow.setValue (s.glow, juce::dontSendNotification);
    apply();
}

void AppearancePanel::apply()
{
    if (updating)
        return;
    ThemeSettings s;
    s.hue = (float) hue.getValue();
    s.saturation = (float) saturation.getValue();
    s.contrast = (float) contrast.getValue();
    s.glow = (float) glow.getValue();
    s.multicolour = multicolourBtn.getToggleState();
    proc.theme.setSettings (s);
    refreshFromTheme();
    if (onChanged)
        onChanged();
}

void AppearancePanel::resized()
{
    auto r = getLocalBounds().reduced (14, 12);
    r.removeFromTop (20); // title, painted
    previewArea = r.removeFromTop (38);
    r.removeFromTop (8);

    for (auto* s : { &hue, &saturation, &contrast, &glow })
    {
        auto row = r.removeFromTop (30);
        row.removeFromTop (11); // caption, painted above the rail
        s->setBounds (row.withTrimmedLeft (66).withTrimmedRight (52));
    }

    r.removeFromTop (6);
    auto presets = r.removeFromTop (20);
    const int w = juce::jmax (56, presets.getWidth() / 3);
    flayrBtn.setBounds (presets.removeFromLeft (w).withTrimmedRight (4));
    ultraBtn.setBounds (presets.removeFromLeft (w).withTrimmedRight (4));
    cyberBtn.setBounds (presets.removeFromLeft (w));

    r.removeFromTop (8);
    auto last = r.removeFromTop (20);
    resetBtn.setBounds (last.removeFromRight (74));
    multicolourBtn.setBounds (last.withTrimmedRight (6));
    if (audioBtn.isVisible())
    {
        r.removeFromTop (10);
        audioBtn.setBounds (r.removeFromTop (20));
    }
    closeBtn.setBounds (getLocalBounds().removeFromTop (30).removeFromRight (30).reduced (7, 7));
}

void AppearancePanel::paint (juce::Graphics& g)
{
    const auto& theme = proc.theme;
    drawPanel (g, getLocalBounds(), 9.0f, false, &theme);
    g.setColour (theme.border());
    g.drawRoundedRectangle (getLocalBounds().toFloat().reduced (0.5f), 9.0f, 1.0f);

    auto r = getLocalBounds().reduced (14, 12);
    g.setColour (text);
    g.setFont (font (11.5f, true));
    g.drawText ("APPEARANCE", r.removeFromTop (20), juce::Justification::centredLeft, false);

    // Live preview: the actual waveform gradient over the loaded track's shape, or a plain gradient
    // rail before anything is loaded. Static, like the real waveform at rest.
    {
        const auto pa = previewArea.toFloat().reduced (0.5f);
        g.setColour (theme.panelSunken());
        g.fillRoundedRectangle (pa, 5.0f);

        // The clip is scoped to the preview only: everything drawn below must stay unclipped.
        juce::Graphics::ScopedSaveState save (g);
        juce::Path clip;
        clip.addRoundedRectangle (pa, 5.0f);
        g.reduceClipRegion (clip);

        const auto* sample = proc.getSample();
        const float gain = sample != nullptr ? waveformDisplayGain (sample->overview.mn, sample->overview.mx) : 1.0f;
        const float mid = pa.getCentreY(), amp = pa.getHeight() * 0.42f * gain;
        if (sample != nullptr && ! sample->overview.mx.empty())
        {
            const int n = (int) sample->overview.mx.size();
            const int w = juce::jmax (1, (int) pa.getWidth());
            for (int x = 0; x < w; ++x)
            {
                const int a = x * n / w;
                const float t = (float) x / juce::jmax (1.0f, (float) w - 1.0f);
                const float mx = juce::jlimit (0.0f, 1.0f, sample->overview.mx[(size_t) a]);
                const float mn = juce::jlimit (-1.0f, 0.0f, sample->overview.mn[(size_t) a]);
                g.setColour (theme.waveformAt (t).withAlpha (0.55f + 0.4f * mx));
                const float y0 = mid - mx * amp, y1 = mid - mn * amp;
                g.fillRect (pa.getX() + (float) x, y0, 1.0f, juce::jmax (1.0f, y1 - y0));
            }
        }
        else
        {
            juce::ColourGradient grad (theme.waveformAt (0.0f), pa.getX(), pa.getY(),
                                       theme.waveformAt (1.0f), pa.getRight(), pa.getY(), false);
            grad.addColour (0.30, theme.waveformAt (0.30f));
            grad.addColour (0.60, theme.waveformAt (0.60f));
            grad.addColour (0.85, theme.waveformAt (0.85f));
            g.setGradientFill (grad);
            g.fillRect (pa.withSizeKeepingCentre (pa.getWidth(), 6.0f));
        }
    }

    g.setColour (theme.borderSoft());
    g.drawRoundedRectangle (previewArea.toFloat().reduced (0.5f), 5.0f, 1.0f);

    // Captions and values sit on the same rows as the rails, so nothing drifts when the font or the
    // window size changes.
    const std::pair<const char*, const juce::Slider*> rows[] = {
        { "HUE", &hue }, { "COLOUR", &saturation }, { "CONTRAST", &contrast }, { "GLOW", &glow } };
    // UTF-8 is decoded explicitly: the compiler does not guarantee the source-charset for literals.
    const juce::String suffixes[] = { juce::String::fromUTF8 ("\xc2\xb0"), "%", "%", "%" };

    for (size_t i = 0; i < 4; ++i)
    {
        const auto* s = rows[i].second;
        const int y = s->getY() - 11;
        g.setColour (dim);
        g.setFont (font (textCaption, true));
        g.drawText (rows[i].first, 14, y, 66, 12, juce::Justification::centredLeft, false);
        g.setColour (textMid);
        g.setFont (monoFont (10.5f, true));
        g.drawText (juce::String ((int) std::lround (s->getValue())) + suffixes[i], getWidth() - 62, y, 48, 12,
                    juce::Justification::centredRight, false);
    }

    // Hairline above the presets, so the panel reads as two deliberate groups.
    g.setColour (theme.borderSoft());
    g.drawHorizontalLine (glow.getBottom() + 8, 14.0f, (float) getWidth() - 14.0f);
}
} // namespace ui
