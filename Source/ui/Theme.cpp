#include "Theme.h"

namespace ui
{
juce::Font font (float size, bool bold)
{
    return juce::Font (juce::FontOptions (size, bold ? juce::Font::bold : juce::Font::plain));
}

juce::Font monoFont (float size, bool bold)
{
    return juce::Font (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(), size,
                                          bold ? juce::Font::bold : juce::Font::plain));
}

juce::Colour padColour (int pad)
{
    // Muted identities: enough difference to follow a slice across waveform and pads, nowhere near
    // the saturation of the old rainbow.
    static const juce::uint32 hues[8] = { 0xff4fb8a8, 0xff6f8fd0, 0xff9b86c9, 0xffc97e9b,
                                          0xffc2a06a, 0xff87b277, 0xff67a8bf, 0xffc98872 };
    return juce::Colour (hues[(pad % 8 + 8) % 8]);
}

juce::Colour stemColour (const juce::String& name, int index)
{
    const auto n = name.toLowerCase();
    if (n.contains ("vocal")) return stemVocals;
    if (n.contains ("drum")) return stemDrums;
    if (n.contains ("bass")) return stemBass;
    if (n.contains ("guitar")) return stemGuitar;
    if (n.contains ("piano")) return stemPiano;
    if (n.contains ("other") || n.contains ("melod")) return stemOther;
    return padColour (index * 3);
}

juce::String padLabel (int pad, int padsPerBank)
{
    return juce::String::charToString ((juce::juce_wchar) ('A' + pad / padsPerBank))
           + juce::String (pad % padsPerBank + 1);
}

juce::juce_wchar padKeyChar (int slot)
{
    static const char* const keys = "awsedftgyhujkol;";
    return (juce::juce_wchar) keys[(slot % 16 + 16) % 16];
}

juce::String timeString (double s)
{
    s = juce::jmax (0.0, s);
    const int m = (int) (s / 60.0);
    return juce::String (m) + ":" + juce::String (s - m * 60.0, 2).paddedLeft ('0', 5);
}

juce::String noteName (int midiNote)
{
    return juce::MidiMessage::getMidiNoteName (midiNote, true, true, 3);
}

void drawPanel (juce::Graphics& g, juce::Rectangle<int> area, float rounded, bool sunken)
{
    const auto b = area.toFloat().reduced (0.5f);
    g.setColour (sunken ? surfaceSunken : surface);
    g.fillRoundedRectangle (b, rounded);
    g.setColour (lineSoft);
    g.drawRoundedRectangle (b, rounded, 1.0f);
}

void drawCaption (juce::Graphics& g, juce::Rectangle<int> area, const juce::String& s, juce::Justification j)
{
    g.setColour (dim);
    g.setFont (font (textCaption, true));
    g.drawText (s, area, j, true);
}

void drawReadout (juce::Graphics& g, juce::Rectangle<int> area, const juce::String& s, float size,
                  juce::Colour c, juce::Justification j, bool bold)
{
    g.setColour (c);
    g.setFont (monoFont (size, bold));
    g.drawText (s, area, j, false);
}

void drawDot (juce::Graphics& g, juce::Point<float> centre, float diameter, juce::Colour c)
{
    g.setColour (c);
    g.fillEllipse (centre.x - diameter * 0.5f, centre.y - diameter * 0.5f, diameter, diameter);
}

//==============================================================================
LookAndFeel::LookAndFeel()
{
    setColour (juce::Slider::textBoxTextColourId, textMid);
    setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
    setColour (juce::Slider::textBoxHighlightColourId, accent.withAlpha (0.25f));
    setColour (juce::Slider::trackColourId, accent);
    setColour (juce::Slider::backgroundColourId, line);
    setColour (juce::Slider::thumbColourId, text);

    setColour (juce::Label::textColourId, text);
    setColour (juce::Label::textWhenEditingColourId, text);
    setColour (juce::Label::backgroundWhenEditingColourId, surfaceRaised);
    setColour (juce::Label::outlineWhenEditingColourId, accent.withAlpha (0.6f));

    setColour (juce::TextEditor::backgroundColourId, surfaceSunken);
    setColour (juce::TextEditor::textColourId, text);
    setColour (juce::TextEditor::highlightColourId, accent.withAlpha (0.28f));
    setColour (juce::TextEditor::outlineColourId, line);

    setColour (juce::ComboBox::backgroundColourId, surfaceRaised);
    setColour (juce::ComboBox::outlineColourId, line);
    setColour (juce::ComboBox::textColourId, textMid);
    setColour (juce::ComboBox::arrowColourId, dim);
    setColour (juce::ComboBox::buttonColourId, juce::Colours::transparentBlack);

    setColour (juce::PopupMenu::backgroundColourId, surfaceRaised);
    setColour (juce::PopupMenu::textColourId, text);
    setColour (juce::PopupMenu::headerTextColourId, dim);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, accent.withAlpha (0.16f));
    setColour (juce::PopupMenu::highlightedTextColourId, accent);

    setColour (juce::TextButton::buttonColourId, surfaceRaised);
    setColour (juce::TextButton::buttonOnColourId, accent);
    setColour (juce::TextButton::textColourOffId, textMid);
    setColour (juce::TextButton::textColourOnId, accent);

    setColour (juce::ProgressBar::backgroundColourId, lineSoft);
    setColour (juce::ProgressBar::foregroundColourId, accent);

    setColour (juce::ScrollBar::thumbColourId, lineStrong);
    setColour (juce::ScrollBar::trackColourId, juce::Colours::transparentBlack);

    setColour (juce::ResizableWindow::backgroundColourId, bg);
}

void LookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                                    float start, float end, juce::Slider& s)
{
    auto b = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h);
    b.removeFromBottom (17.0f); // the value text box lives below the cap
    b.reduce (3.0f, 3.0f);
    const float r = juce::jmin (b.getWidth(), b.getHeight()) * 0.5f;
    if (r < 3.0f)
        return;
    const auto c = b.getCentre();
    const float ang = start + pos * (end - start);
    const float thick = juce::jlimit (2.5f, 5.0f, r * 0.13f);
    const bool bipolar = s.getProperties().contains ("bipolar");
    const float zero = s.getMinimum() < 0.0 && s.getMaximum() > 0.0
                           ? (float) s.valueToProportionOfLength (0.0) : 0.5f;
    const float from = bipolar ? start + zero * (end - start) : start;
    const auto accentColour = s.getProperties().contains ("colour")
                                  ? juce::Colour ((juce::uint32) (juce::int64) s.getProperties()["colour"])
                                  : accent;
    const float alpha = s.isEnabled() ? 1.0f : 0.35f;
    const bool hot = s.isMouseOverOrDragging();

    juce::Path track;
    track.addCentredArc (c.x, c.y, r - thick, r - thick, 0.0f, start, end, true);
    g.setColour ((hot ? lineStrong : line).withMultipliedAlpha (alpha));
    g.strokePath (track, { thick, juce::PathStrokeType::curved, juce::PathStrokeType::rounded });

    if (std::abs (ang - from) > 0.01f)
    {
        juce::Path value;
        value.addCentredArc (c.x, c.y, r - thick, r - thick, 0.0f, juce::jmin (from, ang),
                             juce::jmax (from, ang), true);
        g.setColour (accentColour.withMultipliedAlpha (alpha));
        g.strokePath (value, { thick, juce::PathStrokeType::curved, juce::PathStrokeType::rounded });
    }

    // A flat cap that belongs to the same material family as the buttons and panels.
    const float kr = r - thick * 2.35f;
    g.setColour ((hot ? surfaceRaised.brighter (0.10f) : surfaceRaised).withMultipliedAlpha (alpha));
    g.fillEllipse (c.x - kr, c.y - kr, kr * 2.0f, kr * 2.0f);
    g.setColour ((hot ? lineStrong : line).withMultipliedAlpha (alpha));
    g.drawEllipse (c.x - kr, c.y - kr, kr * 2.0f, kr * 2.0f, 1.0f);

    juce::Path pointer;
    pointer.addRoundedRectangle (-1.1f, -kr + 3.2f, 2.2f, juce::jmax (3.0f, kr * 0.44f), 1.1f);
    g.setColour ((hot ? text : textMid).withMultipliedAlpha (alpha));
    g.fillPath (pointer, juce::AffineTransform::rotation (ang).translated (c.x, c.y));
}

void LookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool over, bool down)
{
    auto r = b.getLocalBounds().toFloat().reduced (0.5f);
    const bool on = b.getToggleState();
    const bool primary = b.getProperties().contains ("primary");
    const bool isDanger = b.getProperties().contains ("danger");
    const auto semantic = b.getProperties().contains ("colour")
                              ? juce::Colour ((juce::uint32) (juce::int64) b.getProperties()["colour"])
                              : accent;
    const float alpha = b.isEnabled() ? 1.0f : 0.32f;

    juce::Colour fill = surfaceRaised, border = line;
    if (primary)
    {
        fill = accent;
        border = accent.brighter (0.15f);
    }
    else if (isDanger)
    {
        fill = on ? ui::danger.withAlpha (0.18f) : surfaceRaised;
        border = on ? ui::danger : line;
    }
    else if (on)
    {
        fill = semantic.withAlpha (0.14f);
        border = semantic.withAlpha (0.85f);
    }
    if (over && ! primary)
        fill = fill.brighter (0.07f);
    if (down)
        fill = fill.brighter (0.10f);

    g.setColour (fill.withMultipliedAlpha (alpha));
    g.fillRoundedRectangle (r, 5.0f);
    g.setColour (border.withMultipliedAlpha (alpha));
    g.drawRoundedRectangle (r, 5.0f, on ? 1.4f : 1.0f);

    if (static_cast<bool> (b.getProperties()["mixed"]))
    {
        g.setColour (warn.withMultipliedAlpha (alpha));
        g.fillRoundedRectangle (r.withTop (r.getBottom() - 2.0f).reduced (3.0f, 0.0f), 1.0f);
    }

    if (b.hasKeyboardFocus (false))
    {
        g.setColour (accent.withAlpha (0.8f * alpha));
        g.drawRoundedRectangle (r.reduced (1.5f), 4.0f, 1.0f);
    }
}

void LookAndFeel::drawButtonText (juce::Graphics& g, juce::TextButton& b, bool, bool)
{
    const bool primary = b.getProperties().contains ("primary");
    const bool isDanger = b.getProperties().contains ("danger");
    const bool on = b.getToggleState();
    auto c = b.findColour (on ? juce::TextButton::textColourOnId : juce::TextButton::textColourOffId);
    if (primary)
        c = bgDeep;
    else if (isDanger && on)
        c = ui::danger;
    else if (on && b.getProperties().contains ("colour"))
        c = juce::Colour ((juce::uint32) (juce::int64) b.getProperties()["colour"]);
    g.setColour (c.withMultipliedAlpha (b.isEnabled() ? 1.0f : 0.4f));
    g.setFont (font (textSmall, primary || on));
    g.drawText (b.getButtonText(), b.getLocalBounds().reduced (6, 1), juce::Justification::centred, true);
}

void LookAndFeel::drawLinearSlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float, float,
                                    juce::Slider::SliderStyle style, juce::Slider& s)
{
    if (style != juce::Slider::LinearHorizontal)
    {
        LookAndFeel_V4::drawLinearSlider (g, x, y, w, h, pos, 0, 0, style, s);
        return;
    }
    const auto track = juce::Rectangle<float> ((float) x, y + h * 0.5f - 2.0f, (float) w, 4.0f);
    g.setColour (line);
    g.fillRoundedRectangle (track, 2.0f);
    const auto c = s.findColour (juce::Slider::trackColourId);
    g.setColour (c.withMultipliedAlpha (s.isEnabled() ? 1.0f : 0.35f));
    g.fillRoundedRectangle (track.withRight (pos), 2.0f);
    const auto cy = (float) y + h * 0.5f;
    g.setColour (text);
    g.fillEllipse (pos - 4.5f, cy - 4.5f, 9.0f, 9.0f);
    g.setColour (surfaceSunken);
    g.fillEllipse (pos - 2.2f, cy - 2.2f, 4.4f, 4.4f);
}

void LookAndFeel::drawComboBox (juce::Graphics& g, int w, int h, bool isButtonDown, int, int,
                                int, int, juce::ComboBox& box)
{
    auto r = juce::Rectangle<float> (0.0f, 0.0f, (float) w, (float) h).reduced (0.5f);
    const bool hot = box.isMouseOverOrDragging() || isButtonDown;
    g.setColour ((hot ? surfaceRaised.brighter (0.08f) : surfaceRaised).withMultipliedAlpha (box.isEnabled() ? 1.0f : 0.4f));
    g.fillRoundedRectangle (r, 4.0f);
    g.setColour ((hot ? lineStrong : line).withMultipliedAlpha (box.isEnabled() ? 1.0f : 0.4f));
    g.drawRoundedRectangle (r, 4.0f, 1.0f);

    juce::Path arrow;
    const float cx = (float) w - 14.0f, cy = (float) h * 0.5f;
    arrow.addTriangle (cx - 4.0f, cy - 2.0f, cx + 4.0f, cy - 2.0f, cx, cy + 3.0f);
    g.setColour (dim);
    g.fillPath (arrow);
}

juce::Font LookAndFeel::getTextButtonFont (juce::TextButton&, int)
{
    return font (textSmall, true);
}
} // namespace ui
