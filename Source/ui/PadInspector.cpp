#include "PadInspector.h"

using namespace chop;

namespace ui
{
namespace
{
constexpr int mixedId = 100;
}

PadInspector::PadInspector (FlayrChopProcessor& processor) : proc (processor)
{
    // The workspace tab already names this section, so no second heading is drawn here.
    sectionCaption.setVisible (false);
    sectionCaption.setText ("SELECTED PAD", juce::dontSendNotification);
    sectionCaption.setFont (font (textCaption, true));
    sectionCaption.setColour (juce::Label::textColourId, dim);

    addAndMakeVisible (title);
    title.setFont (font (textValue, true));
    title.setColour (juce::Label::textColourId, text);
    addAndMakeVisible (info);
    info.setFont (font (textSmall));
    info.setColour (juce::Label::textColourId, dim);

    addAndMakeVisible (clearBtn);
    clearBtn.setTooltip ("Reset every selected pad");
    clearBtn.onClick = [this] { editPad ([] (Pad& p) { p = Pad {}; }, "Reset pads"); };
    addAndMakeVisible (favoriteBtn);
    favoriteBtn.setClickingTogglesState (true);
    favoriteBtn.getProperties().set ("colour", (juce::int64) warn.getARGB());
    favoriteBtn.setTooltip ("Favourites survive auto-chop");
    favoriteBtn.onClick = [this] { editPad ([this] (Pad& p) { p.favorite = favoriteBtn.getToggleState(); }, "Favorite"); };

    addAndMakeVisible (noteBtn);
    noteBtn.setTooltip ("MIDI note: click, then play a note to map this pad to it");
    noteBtn.onClick = [this] {
        if (proc.isMidiLearning())
            proc.cancelMidiLearn();
        else
            proc.startMidiLearn (primaryPad());
        refresh();
    };

    addAndMakeVisible (advancedBtn);
    advancedBtn.setClickingTogglesState (true);
    advancedBtn.setToggleState (advancedOpen, juce::dontSendNotification);
    advancedBtn.setTooltip ("Mode, choke, reverse and the stems this pad plays");
    advancedBtn.onClick = [this] {
        advancedOpen = advancedBtn.getToggleState();
        advancedBtn.setButtonText (advancedOpen ? juce::String::fromUTF8 ("MODE & STEMS \xe2\x96\xbe")
                                                : juce::String::fromUTF8 ("MODE & STEMS \xe2\x96\xb8"));
        resized();
        repaint();
    };
    advancedBtn.setButtonText (advancedOpen ? juce::String::fromUTF8 ("MODE & STEMS \xe2\x96\xbe")
                                            : juce::String::fromUTF8 ("MODE & STEMS \xe2\x96\xb8"));

    setupKnob (padGain, "LEVEL");
    padGain.slider.setRange (-24.0, 12.0, 0.1);
    padGain.slider.setTextValueSuffix (" dB");
    padGain.slider.setDoubleClickReturnValue (true, 0.0);
    padGain.slider.onValueChange = [this] { editPad ([this] (Pad& p) { p.gainDb = (float) padGain.slider.getValue(); }, "Pad level"); };

    setupKnob (padPan, "PAN");
    padPan.slider.setRange (-1.0, 1.0, 0.01);
    padPan.slider.getProperties().set ("bipolar", true);
    padPan.slider.setDoubleClickReturnValue (true, 0.0);
    padPan.slider.onValueChange = [this] { editPad ([this] (Pad& p) { p.pan = (float) padPan.slider.getValue(); }, "Pad pan"); };

    setupKnob (padFilter, "FILTER");
    padFilter.slider.setRange (-1.0, 1.0, 0.01);
    padFilter.slider.getProperties().set ("bipolar", true);
    padFilter.slider.setTooltip ("Left: low-pass. Right: high-pass.");
    padFilter.slider.setDoubleClickReturnValue (true, 0.0);
    padFilter.slider.onValueChange = [this] { editPad ([this] (Pad& p) { p.filter = (float) padFilter.slider.getValue(); }, "Pad filter"); };

    setupKnob (padAttack, "ATTACK");
    padAttack.slider.setRange (0.0, 2000.0, 0.1);
    padAttack.slider.setSkewFactorFromMidPoint (60.0);
    padAttack.slider.setTextValueSuffix (" ms");
    padAttack.slider.onValueChange = [this] { editPad ([this] (Pad& p) { p.attackMs = (float) padAttack.slider.getValue(); }, "Pad attack"); };

    setupKnob (padRelease, "RELEASE");
    padRelease.slider.setRange (1.0, 4000.0, 0.1);
    padRelease.slider.setSkewFactorFromMidPoint (150.0);
    padRelease.slider.setTextValueSuffix (" ms");
    padRelease.slider.onValueChange = [this] { editPad ([this] (Pad& p) { p.releaseMs = (float) padRelease.slider.getValue(); }, "Pad release"); };

    setupKnob (padKey, "PITCH");
    padKey.slider.setRange (-24.0, 24.0, 1.0);
    padKey.slider.setTextValueSuffix (" st");
    padKey.slider.getProperties().set ("bipolar", true);
    padKey.slider.setTooltip ("Change this pad's key, keeping its length (HQ Stretch)");
    padKey.slider.setDoubleClickReturnValue (true, 0.0);
    padKey.slider.onValueChange = [this] { editPad ([this] (Pad& p) { p.keyShift = (float) padKey.slider.getValue(); }, "Pad pitch"); };

    setupKnob (padStretch, "STRETCH");
    padStretch.slider.setRange (-75.0, 300.0, 1.0);
    padStretch.slider.setTextValueSuffix (" %");
    padStretch.slider.getProperties().set ("bipolar", true);
    padStretch.slider.setTooltip ("Make this pad longer or shorter, keeping its pitch");
    padStretch.slider.setDoubleClickReturnValue (true, 0.0);
    padStretch.slider.onValueChange = [this] { editPad ([this] (Pad& p) { p.stretch = (float) padStretch.slider.getValue(); }, "Pad stretch"); };

    addAndMakeVisible (playbackCaption);
    playbackCaption.setText ("PLAYBACK", juce::dontSendNotification);
    playbackCaption.setFont (font (textCaption, true));
    playbackCaption.setColour (juce::Label::textColourId, dim);

    addAndMakeVisible (padMode);
    padMode.addItemList ({ "Trigger", "Gate", "Loop" }, 1);
    padMode.addItem ("Mixed", mixedId);
    padMode.setItemEnabled (mixedId, false);
    padMode.onChange = [this] {
        if (updating || padMode.getSelectedId() <= 0 || padMode.getSelectedId() == mixedId)
            return;
        editPad ([this] (Pad& p) { p.mode = (PadMode) (padMode.getSelectedId() - 1); }, "Playback mode");
    };
    addAndMakeVisible (padChoke);
    padChoke.addItem ("No choke", 1);
    for (int c = 1; c <= 8; ++c)
        padChoke.addItem ("Choke " + juce::String (c), c + 1);
    padChoke.addItem ("Mixed", mixedId);
    padChoke.setItemEnabled (mixedId, false);
    padChoke.onChange = [this] {
        if (updating || padChoke.getSelectedId() <= 0 || padChoke.getSelectedId() == mixedId)
            return;
        editPad ([this] (Pad& p) { p.choke = padChoke.getSelectedId() - 1; }, "Choke group");
    };

    addAndMakeVisible (padReverse);
    padReverse.setClickingTogglesState (true);
    padReverse.setTooltip ("Play this slice backwards");
    padReverse.onClick = [this] { editPad ([this] (Pad& p) { p.reverse = padReverse.getToggleState(); }, "Reverse"); };

    for (int i = 0; i < kMaxStems; ++i)
    {
        auto& b = padStems[(size_t) i];
        b.setClickingTogglesState (true);
        b.onClick = [this, i] {
            editPad ([this, i] (Pad& p) {
                if (padStems[(size_t) i].getToggleState()) p.stemMask |= (1u << i);
                else p.stemMask &= ~(1u << i);
            }, "Stem mask");
        };
        addChildComponent (b);
    }
}

void PadInspector::setupKnob (Knob& k, const juce::String& name)
{
    addAndMakeVisible (k.slider);
    k.slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 80, 15);
    k.slider.setColour (juce::Slider::textBoxTextColourId, textMid);
    addAndMakeVisible (k.label);
    k.label.setText (name, juce::dontSendNotification);
    k.label.setFont (font (9.5f, true));
    k.label.setColour (juce::Label::textColourId, dim);
    k.label.setJustificationType (juce::Justification::centred);
}

void PadInspector::setMixed (Knob& k, bool mixed)
{
    if (k.slider.mixed != mixed)
    {
        k.slider.mixed = mixed;
        k.slider.setColour (juce::Slider::textBoxTextColourId, mixed ? warn : textMid);
        k.slider.updateText();
        k.slider.repaint();
    }
    k.label.setColour (juce::Label::textColourId, mixed ? warn : dim);
}

bool PadInspector::valueIsMixed (const std::function<float (const Pad&)>& get) const
{
    const auto sel = proc.getSelection();
    bool first = true;
    float firstValue = 0.0f;
    for (int i : sel)
    {
        const float v = get (proc.getPad (i));
        if (first)
        {
            firstValue = v;
            first = false;
        }
        else if (std::abs (v - firstValue) > 1e-3f)
            return true;
    }
    return false;
}

void PadInspector::editPad (const std::function<void (Pad&)>& fn, const juce::String& editName)
{
    if (updating)
        return;
    // Every selected pad gets the same change, empty pads included: their settings are real pad
    // state (saved with the project), and the selection must mean what it shows. One snapshot is
    // published for the whole gesture, and it is one undo step.
    auto selection = proc.getSelection();
    if (selection.empty())
        selection.push_back (primaryPad());
    proc.updatePads (selection, fn, editName);
    refresh();
    if (onChanged) onChanged();
}

void PadInspector::refresh()
{
    const juce::ScopedValueSetter<bool> guard (updating, true);
    const auto sel = proc.getSelection();
    const int i = primaryPad();
    const auto p = proc.getPad (i);
    const auto& names = proc.getStemNames();

    const bool gainMixed = valueIsMixed ([] (const Pad& q) { return q.gainDb; });
    const bool panMixed = valueIsMixed ([] (const Pad& q) { return q.pan; });
    const bool filterMixed = valueIsMixed ([] (const Pad& q) { return q.filter; });
    const bool attackMixed = valueIsMixed ([] (const Pad& q) { return q.attackMs; });
    const bool releaseMixed = valueIsMixed ([] (const Pad& q) { return q.releaseMs; });
    const bool keyMixed = valueIsMixed ([] (const Pad& q) { return q.keyShift; });
    const bool stretchMixed = valueIsMixed ([] (const Pad& q) { return q.stretch; });
    const bool modeMixed = valueIsMixed ([] (const Pad& q) { return (float) q.mode; });
    const bool chokeMixed = valueIsMixed ([] (const Pad& q) { return (float) q.choke; });
    const bool reverseMixed = valueIsMixed ([] (const Pad& q) { return q.reverse ? 1.0f : 0.0f; });
    const bool favoriteMixed = valueIsMixed ([] (const Pad& q) { return q.favorite ? 1.0f : 0.0f; });

    const bool anyMixed = gainMixed || panMixed || filterMixed || attackMixed || releaseMixed || keyMixed
                          || stretchMixed || modeMixed || chokeMixed || reverseMixed || favoriteMixed;

    if (sel.size() > 1)
    {
        title.setText (juce::String ((int) sel.size()) + " PADS", juce::dontSendNotification);
        title.setColour (juce::Label::textColourId, anyMixed ? warn : text);
        info.setText (anyMixed ? "Values differ - MIXED controls change every selected pad."
                               : "Changes apply to every selected pad.",
                      juce::dontSendNotification);
        info.setColour (juce::Label::textColourId, dim);
    }
    else
    {
        title.setText ("PAD " + padLabel (i), juce::dontSendNotification);
        title.setColour (juce::Label::textColourId, p.hasCue() ? text : dim);
        if (p.hasCue())
        {
            const int note = proc.getPadNote (i);
            info.setText (timeString (p.cue) + "   " + juce::String (proc.padEnd (i) - p.cue, 2) + " s   "
                              + padLabel (i) + "   note " + (note >= 0 ? noteName (note) : juce::String ("none")),
                          juce::dontSendNotification);
        }
        else
            info.setText ("Empty. Play the track and hit this pad, or drag on the waveform.",
                          juce::dontSendNotification);
        info.setColour (juce::Label::textColourId, p.hasCue() ? dim : dim.withAlpha (0.8f));
    }

    padGain.slider.setValue (p.gainDb, juce::dontSendNotification);
    padPan.slider.setValue (p.pan, juce::dontSendNotification);
    padFilter.slider.setValue (p.filter, juce::dontSendNotification);
    padAttack.slider.setValue (p.attackMs, juce::dontSendNotification);
    padRelease.slider.setValue (p.releaseMs, juce::dontSendNotification);
    padKey.slider.setValue (p.keyShift, juce::dontSendNotification);
    padStretch.slider.setValue (p.stretch, juce::dontSendNotification);
    setMixed (padGain, gainMixed);
    setMixed (padPan, panMixed);
    setMixed (padFilter, filterMixed);
    setMixed (padAttack, attackMixed);
    setMixed (padRelease, releaseMixed);
    setMixed (padKey, keyMixed);
    setMixed (padStretch, stretchMixed);

    padMode.setSelectedId (modeMixed ? mixedId : (int) p.mode + 1, juce::dontSendNotification);
    padChoke.setSelectedId (chokeMixed ? mixedId : p.choke + 1, juce::dontSendNotification);
    padReverse.setToggleState (p.reverse, juce::dontSendNotification);
    if (reverseMixed) padReverse.getProperties().set ("mixed", true); else padReverse.getProperties().remove ("mixed");
    favoriteBtn.setToggleState (p.favorite, juce::dontSendNotification);
    if (favoriteMixed) favoriteBtn.getProperties().set ("mixed", true); else favoriteBtn.getProperties().remove ("mixed");
    favoriteBtn.setButtonText (p.favorite ? juce::String::fromUTF8 ("\xe2\x98\x85 FAVORITE")
                                          : juce::String::fromUTF8 ("\xe2\x98\x86 FAVORITE"));

    const int note = proc.getPadNote (i);
    const bool learning = proc.getMidiLearnPad() == i;
    noteBtn.setButtonText (learning ? "PLAY..." : (note >= 0 ? noteName (note) : juce::String ("--")));
    noteBtn.setColour (juce::TextButton::textColourOffId, learning ? warn : textMid);
    noteBtn.setTooltip (learning ? "Waiting for a note... click to cancel"
                                 : "MIDI note: click, then play a note to map this pad to it");
    clearBtn.setEnabled (! sel.empty());

    const int stemCount = names.size();
    for (int st = 0; st < kMaxStems; ++st)
    {
        auto& b = padStems[(size_t) st];
        const bool visible = st < stemCount && advancedOpen;
        b.setVisible (visible);
        if (! visible)
            continue;
        const bool stemMixed = valueIsMixed ([st] (const Pad& q) { return (float) ((q.stemMask >> st) & 1u); });
        b.setButtonText (names[st].toUpperCase());
        b.getProperties().set ("colour", (juce::int64) proc.theme.stemColour (names[st], st).getARGB());
        if (stemMixed) b.getProperties().set ("mixed", true); else b.getProperties().remove ("mixed");
        b.setToggleState ((p.stemMask >> st) & 1u, juce::dontSendNotification);
    }

    repaint();
    if (stemCount != lastStemCount)
    {
        // A new stem set changes the secondary row; do the structural relayout once, not on every
        // pad edit or selection change.
        lastStemCount = stemCount;
        resized();
    }
}

void PadInspector::setAdvancedOpen (bool shouldBeOpen)
{
    advancedOpen = shouldBeOpen;
    advancedBtn.setToggleState (advancedOpen, juce::dontSendNotification);
    advancedBtn.setButtonText (advancedOpen ? juce::String::fromUTF8 ("MODE & STEMS \xe2\x96\xbe")
                                            : juce::String::fromUTF8 ("MODE & STEMS \xe2\x96\xb8"));
    refresh();
    resized();
    repaint();
}

void PadInspector::layoutKnobs (juce::Rectangle<int> area)
{
    const bool oneRow = area.getWidth() >= 430;
    const int count = 7;
    const int perRow = oneRow ? count : 4;
    const int rows = (count + perRow - 1) / perRow;
    const int kw = area.getWidth() / perRow;
    const int kh = area.getHeight() / rows;

    Knob* knobs[] = { &padGain, &padPan, &padFilter, &padAttack, &padRelease, &padKey, &padStretch };
    for (int n = 0; n < count; ++n)
    {
        const int row = n / perRow, col = n % perRow;
        auto c = juce::Rectangle<int> (area.getX() + col * kw, area.getY() + row * kh, kw, kh).reduced (2, 0);
        knobs[n]->label.setBounds (c.removeFromTop (13));
        knobs[n]->slider.setBounds (c);
    }
}

void PadInspector::resized()
{
    auto r = getLocalBounds().reduced (12, 9);

    auto header = r.removeFromTop (24);
    advancedBtn.setBounds (header.removeFromRight (108).reduced (0, 3));
    header.removeFromRight (5);
    clearBtn.setBounds (header.removeFromRight (56).reduced (0, 3));
    header.removeFromRight (5);
    favoriteBtn.setBounds (header.removeFromRight (88).reduced (0, 3));
    title.setBounds (header);
    auto infoRow = r.removeFromTop (16);
    noteBtn.setBounds (infoRow.removeFromRight (62));
    info.setBounds (infoRow);
    r.removeFromTop (6);

    auto hairline = r.removeFromTop (1);
    juce::ignoreUnused (hairline);
    r.removeFromTop (6);

    const bool oneRow = r.getWidth() >= 430;
    essentialArea = r.removeFromTop (oneRow ? 82 : 164);
    layoutKnobs (essentialArea);

    r.removeFromTop (5);
    secondaryArea = r;
    const bool roomForHint = r.getHeight() > 116;
    if (roomForHint)
        secondaryArea = r.withTrimmedBottom (22);

    if (! advancedOpen)
    {
        for (auto* c : std::initializer_list<juce::Component*> { &playbackCaption, &padMode, &padChoke, &padReverse })
            c->setVisible (false);
        for (auto& b : padStems)
            b.setVisible (false);
        return;
    }

    for (auto* c : std::initializer_list<juce::Component*> { &playbackCaption, &padMode, &padChoke, &padReverse })
        c->setVisible (true);

    playbackCaption.setBounds (secondaryArea.removeFromTop (13));
    auto row = secondaryArea.removeFromTop (26);
    const int w3 = row.getWidth() / 3;
    padMode.setBounds (row.removeFromLeft (w3).reduced (1, 1));
    padChoke.setBounds (row.removeFromLeft (w3).reduced (1, 1));
    padReverse.setBounds (row.reduced (1, 1));

    const auto& names = proc.getStemNames();
    if (names.isEmpty())
    {
        // A resize must not resurrect the old stem filters after the processor has removed stems.
        for (auto& b : padStems)
            b.setVisible (false);
        return;
    }

    if (secondaryArea.getHeight() >= 40)
    {
        secondaryArea.removeFromTop (7);
        auto cap = secondaryArea.removeFromTop (12);
        juce::ignoreUnused (cap);
        auto stemRow = secondaryArea.removeFromTop (24);
        const int sw = stemRow.getWidth() / juce::jmax (1, juce::jmin (kMaxStems, names.size()));
        for (auto& b : padStems)
            b.setBounds (stemRow.removeFromLeft (sw).reduced (1, 1));
    }
}

void PadInspector::paint (juce::Graphics& g)
{
    // The workspace provides the surface; the inspector only draws its own hairlines.

    // Hairline under the header.
    const int y = 9 + 24 + 16 + 6;
    g.setColour (lineSoft);
    g.drawHorizontalLine (y, 12.0f, (float) getWidth() - 12.0f);

    if (advancedOpen)
    {
        if (! proc.getStemNames().isEmpty() && padStems[0].isVisible())
        {
            g.setFont (font (textCaption, true));
            g.setColour (dim);
            g.drawText ("PLAYS STEMS", padStems[0].getX(), padStems[0].getY() - 12, 200, 12,
                        juce::Justification::left, false);
        }
    }
    else
    {
        const auto p = proc.getPad (primaryPad());
        juce::String summary = p.mode == PadMode::Gate ? "GATE" : p.mode == PadMode::Loop ? "LOOP" : "TRIGGER";
        if (p.reverse) summary << "  /  REVERSE";
        summary << "  /  " << (p.stemMask == 0xffffffffu || proc.numStems() == 0 ? "ALL STEMS" : "SELECTED STEMS");
        g.setColour (dim);
        g.setFont (font (textSmall));
        g.drawText (summary, secondaryArea.getX(), secondaryArea.getY(), secondaryArea.getWidth(), 20,
                    juce::Justification::left, false);
    }

    if (getHeight() >= 240)
    {
        g.setColour (dim.withAlpha (0.65f));
        g.setFont (font (9.5f));
        g.drawText ("Drag any pad into your DAW or Finder to export its slice.",
                    getLocalBounds().removeFromBottom (20).reduced (14, 0), juce::Justification::bottomLeft, false);
    }
}
} // namespace ui
