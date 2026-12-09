#pragma once

#include <juce_audio_utils/juce_audio_utils.h>

// The editor's design system: one place for colour, type, spacing and the look of every control.
// Components use these tokens instead of local paint constants, so the instrument keeps one
// material language as it grows.
namespace ui
{
// Surfaces: near-black graphite with a small number of distinct levels.
inline const juce::Colour bg           { 0xff0a0c10 };
inline const juce::Colour bgDeep       { 0xff07090c };
inline const juce::Colour surface      { 0xff12151b };
inline const juce::Colour surfaceRaised{ 0xff181c23 };
inline const juce::Colour surfaceSunken{ 0xff0c0f14 };
inline const juce::Colour hover        { 0xff1e232c };

// Hairlines instead of a card around every group.
inline const juce::Colour line         { 0xff242a33 };
inline const juce::Colour lineSoft     { 0xff1b2028 };
inline const juce::Colour lineStrong   { 0xff343c49 };

inline const juce::Colour text         { 0xffe8ecf2 };
inline const juce::Colour textMid      { 0xffa6afbd };
inline const juce::Colour dim          { 0xff707a89 };

// One primary accent for selection, active transport and meaningful interaction.
inline const juce::Colour accent       { 0xff3ce6c5 };
inline const juce::Colour accentSoft   { 0xff1b6f61 };
inline const juce::Colour warn         { 0xfff0b457 }; // low confidence / favourites
inline const juce::Colour danger       { 0xffff647c };

// Stem colours keep their meaning, but are only loud inside the stem mixer.
inline const juce::Colour stemVocals   { 0xffff6f9c };
inline const juce::Colour stemDrums    { 0xfff0b457 };
inline const juce::Colour stemBass     { 0xff6f8dff };
inline const juce::Colour stemGuitar   { 0xff8fd06a };
inline const juce::Colour stemPiano    { 0xffb58cff };
inline const juce::Colour stemOther    { 0xff3ce6c5 };

// Type scale.
constexpr float textCaption = 10.0f;
constexpr float textSmall   = 11.0f;
constexpr float textBody    = 12.5f;
constexpr float textValue   = 17.0f;
constexpr float textTitle   = 20.0f;

// Spacing and shape.
constexpr int gutter = 12;
constexpr int gap = 8;
constexpr float radius = 7.0f;

juce::Font font (float size, bool bold = false);
juce::Font monoFont (float size, bool bold = false);

// Muted per-pad identity. Used for cue flags, slice tints and pad markers - never as the only way
// to tell one state from another.
juce::Colour padColour (int pad);
juce::Colour stemColour (const juce::String& name, int index);

juce::String padLabel (int pad, int padsPerBank = 16);
juce::juce_wchar padKeyChar (int slot); // A W S E D F T G Y H U J K O L ;
juce::String timeString (double seconds);
juce::String noteName (int midiNote);

// Shared painting helpers.
void drawPanel (juce::Graphics&, juce::Rectangle<int>, float rounded = radius, bool sunken = false);
void drawCaption (juce::Graphics&, juce::Rectangle<int>, const juce::String&,
                  juce::Justification = juce::Justification::centredLeft);
void drawReadout (juce::Graphics&, juce::Rectangle<int>, const juce::String&, float size,
                  juce::Colour, juce::Justification = juce::Justification::centredLeft, bool bold = true);
void drawDot (juce::Graphics&, juce::Point<float>, float diameter, juce::Colour);

class LookAndFeel : public juce::LookAndFeel_V4
{
public:
    LookAndFeel();

    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos,
                           float start, float end, juce::Slider&) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool over, bool down) override;
    void drawButtonText (juce::Graphics&, juce::TextButton&, bool over, bool down) override;
    void drawLinearSlider (juce::Graphics&, int x, int y, int w, int h, float pos, float min, float max,
                           juce::Slider::SliderStyle, juce::Slider&) override;
    void drawComboBox (juce::Graphics&, int w, int h, bool isButtonDown, int buttonX, int buttonY,
                       int buttonW, int buttonH, juce::ComboBox&) override;
    juce::Font getTextButtonFont (juce::TextButton&, int height) override;
    juce::Font getComboBoxFont (juce::ComboBox&) override { return font (textSmall + 0.5f); }
    juce::Font getPopupMenuFont() override { return font (textSmall + 0.5f); }
    juce::Font getLabelFont (juce::Label&) override { return font (textBody); }
};
} // namespace ui
