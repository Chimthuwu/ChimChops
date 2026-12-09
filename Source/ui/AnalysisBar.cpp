#include "AnalysisBar.h"

using namespace chop;

namespace ui
{
AnalysisBar::AnalysisBar (FlayrChopProcessor& p) : proc (p)
{
    for (auto* l : { &keyFrom, &keyArrow, &bpmFrom, &bpmArrow, &bpmTo, &renderLabel })
        addAndMakeVisible (*l);

    keyFrom.setFont (monoFont (19.0f, true));
    keyFrom.setColour (juce::Label::textColourId, text);
    keyFrom.setJustificationType (juce::Justification::centredLeft);
    keyFrom.setTooltip ("Detected key. Click to correct it.");
    keyFrom.addMouseListener (this, false);

    bpmFrom.setFont (monoFont (19.0f, true));
    bpmFrom.setColour (juce::Label::textColourId, text);
    bpmFrom.setJustificationType (juce::Justification::centredLeft);
    bpmFrom.setEditable (false, false);
    bpmFrom.setTooltip ("Detected tempo. Click for alternatives or to type a value.");
    bpmFrom.addMouseListener (this, false);
    bpmFrom.onTextChange = [this] {
        const double v = bpmFrom.getText().retainCharacters ("0123456789.").getDoubleValue();
        if (v > 20.0)
            proc.setSampleBpm (v);
        refresh();
    };

    keyArrow.setText (juce::String::fromUTF8 ("\xe2\x86\x92"), juce::dontSendNotification);
    bpmArrow.setText (juce::String::fromUTF8 ("\xe2\x86\x92"), juce::dontSendNotification);
    for (auto* l : { &keyArrow, &bpmArrow })
    {
        l->setFont (font (14.0f));
        l->setColour (juce::Label::textColourId, dim);
        l->setJustificationType (juce::Justification::centred);
    }
    bpmTo.setFont (monoFont (19.0f, true));
    bpmTo.setColour (juce::Label::textColourId, proc.theme.accent());
    bpmTo.setJustificationType (juce::Justification::centredLeft);
    renderLabel.setFont (font (9.5f, true));
    renderLabel.setColour (juce::Label::textColourId, warn);
    renderLabel.setJustificationType (juce::Justification::centredRight);
    renderLabel.setInterceptsMouseClicks (false, false);

    addAndMakeVisible (keyTo);
    keyTo.setTextWhenNothingSelected ("-");
    keyTo.setColour (juce::ComboBox::textColourId, proc.theme.accent());
    keyTo.setTooltip ("Target key. Flayr Chop shifts by the shortest route.");
    keyTo.onChange = [this] { if (keyTo.getSelectedId() > 0) setTargetKey (keyTo.getSelectedId() - 1); };

    for (auto* b : { &keyDown, &keyUp, &halfBtn, &doubleBtn, &tapBtn })
        addAndMakeVisible (*b);
    keyDown.setTooltip ("Shift the whole track down a semitone");
    keyDown.onClick = [this] {
        auto* prm = proc.apvts.getParameter ("keyShift");
        prm->setValueNotifyingHost (prm->convertTo0to1 (juce::jmax (-12.0f, prm->convertFrom0to1 (prm->getValue()) - 1.0f)));
        refresh();
    };
    keyUp.setTooltip ("Shift the whole track up a semitone");
    keyUp.onClick = [this] {
        auto* prm = proc.apvts.getParameter ("keyShift");
        prm->setValueNotifyingHost (prm->convertTo0to1 (juce::jmin (12.0f, prm->convertFrom0to1 (prm->getValue()) + 1.0f)));
        refresh();
    };
    halfBtn.setTooltip ("The tempo was detected double: halve it");
    halfBtn.onClick = [this] { proc.setSampleBpm (proc.getSampleBpm() * 0.5); refresh(); };
    doubleBtn.setTooltip ("The tempo was detected half: double it");
    doubleBtn.onClick = [this] { proc.setSampleBpm (proc.getSampleBpm() * 2.0); refresh(); };
    tapBtn.setTooltip ("Tap along to the track's beat to set its tempo");
    tapBtn.onClick = [this] { tap(); };

    addAndMakeVisible (tempoMode);
    tempoMode.addItemList ({ "Original", "Host Sync", "Manual" }, 1);
    tempoMode.setTooltip ("Original tempo, follow the host, or set a tempo by hand");
    tempoModeAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, "tempoMode", tempoMode);
    tempoMode.onChange = [this] { refresh(); if (onChanged) onChanged(); };

    addChildComponent (manualTempo);
    manualTempo.setColour (juce::Slider::textBoxTextColourId, proc.theme.accent());
    manualTempoAtt = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, "tempo", manualTempo);

    addAndMakeVisible (pitchTimeBtn);
    pitchTimeBtn.setClickingTogglesState (true);
    pitchTimeBtn.setTooltip ("On: key and tempo change independently with high-quality stretching. Off: tape style.");
    pitchTimeAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, "stretch", pitchTimeBtn);

    addAndMakeVisible (formantBtn);
    formantBtn.setClickingTogglesState (true);
    formantBtn.setTooltip ("Keep vocal character when shifting key");
    formantAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, "formant", formantBtn);
}

void AnalysisBar::resized()
{
    auto r = getLocalBounds().reduced (14, 7);
    r.removeFromTop (19); // captions and the DETECTED / TARGET markers are painted above the controls
    auto row = r.removeFromTop (juce::jmin (rowH, r.getHeight()));

    const int keyW = juce::jlimit (232, 300, (int) (row.getWidth() * 0.33f));
    auto keyArea = row.removeFromLeft (keyW);
    row.removeFromLeft (gapLarge);
    auto tempoArea = row;

    keyFrom.setBounds (keyArea.removeFromLeft (58));
    keyArrow.setBounds (keyArea.removeFromLeft (16));
    keyTo.setBounds (keyArea.removeFromLeft (juce::jmin (116, juce::jmax (88, keyArea.getWidth() - 72))).reduced (0, 1));
    keyArea.removeFromLeft (5);
    keyDown.setBounds (keyArea.removeFromLeft (34).reduced (1, 1));
    keyUp.setBounds (keyArea.removeFromLeft (34).reduced (1, 1));

    tempoMode.setBounds (tempoArea.removeFromLeft (100).reduced (0, 1));
    tempoArea.removeFromLeft (6);
    bpmFrom.setBounds (tempoArea.removeFromLeft (60));
    halfBtn.setBounds (tempoArea.removeFromLeft (38).reduced (1, 1));
    doubleBtn.setBounds (tempoArea.removeFromLeft (38).reduced (1, 1));
    tapBtn.setBounds (tempoArea.removeFromLeft (56).reduced (1, 1));
    bpmArrow.setBounds (tempoArea.removeFromLeft (16));
    auto target = tempoArea.removeFromLeft (78);
    bpmTo.setBounds (target);
    manualTempo.setBounds (target.reduced (0, 1));

    // Processing modes read as their own group, anchored to the right rather than squeezed between
    // the tempo corrections.
    tempoArea.removeFromLeft (8);
    formantBtn.setBounds (tempoArea.removeFromRight (juce::jmin (120, juce::jmax (0, tempoArea.getWidth()))).reduced (0, 1));
    tempoArea.removeFromRight (6);
    pitchTimeBtn.setBounds (tempoArea.removeFromRight (juce::jmin (130, juce::jmax (0, tempoArea.getWidth()))).reduced (0, 1));

    // Status sits in the caption row, so it can never overlap a control.
    constexpr int renderLabelWidth = 120;
    renderLabel.setBounds (getWidth() - renderLabelWidth - 14, 5, renderLabelWidth, 14);
}

void AnalysisBar::paint (juce::Graphics& g)
{
    drawPanel (g, getLocalBounds(), cardRadius);

    const auto captionY = 8;
    const auto microY = 18;
    const auto sourceX = keyFrom.getX();
    const auto targetX = keyTo.getX();
    const auto bpmSourceX = bpmFrom.getX();
    const auto bpmTargetX = bpmTo.getX();

    // Group titles on the left edge of each block.
    g.setFont (font (textMicro, true));
    const auto groupCaption = [&] (int x, const juce::String& s) {
        g.setColour (dim);
        g.drawText (s, x, captionY, 120, 12, juce::Justification::left, false);
    };
    groupCaption (sourceX, "KEY");
    groupCaption (tempoMode.getX(), "TEMPO");

    // Source -> destination: detected values are neutral metadata, targets carry the accent.
    g.setFont (font (textMicro, false));
    g.setColour (dim.withAlpha (0.85f));
    g.drawText ("DETECTED", sourceX, microY, 70, 9, juce::Justification::left, false);
    g.drawText ("DETECTED", bpmSourceX, microY, 70, 9, juce::Justification::left, false);
    g.setColour (proc.theme.accent().withAlpha (0.75f));
    g.drawText ("TARGET", targetX, microY, 70, 9, juce::Justification::left, false);
    g.drawText ("TARGET", bpmTargetX, microY, 70, 9, juce::Justification::left, false);

    // Processing group caption, aligned with the two mode buttons it describes.
    if (pitchTimeBtn.getWidth() > 0)
    {
        g.setFont (font (textMicro, true));
        g.setColour (dim);
        g.drawText ("PROCESSING", pitchTimeBtn.getX(), captionY,
                    formantBtn.getRight() - pitchTimeBtn.getX(), 12, juce::Justification::left, false);
        g.setColour (lineSoft);
        g.drawVerticalLine (pitchTimeBtn.getX() - 8, 6.0f, (float) getHeight() - 6.0f);
    }

    // A hairline between key and tempo keeps the two source -> target pairs distinct.
    g.setColour (lineSoft);
    g.drawVerticalLine (bpmFrom.getX() - gapLarge / 2, 6.0f, (float) getHeight() - 6.0f);
}

void AnalysisBar::refresh()
{
    const auto* s = proc.getSample();
    const bool minor = proc.isSampleMinor();

    keyFrom.setText (s ? juce::String (analysis::keyName (proc.getSampleKey(), minor)) : "-", juce::dontSendNotification);
    keyTo.clear (juce::dontSendNotification);
    for (int k = 0; k < 12; ++k)
    {
        int shift = ((k - proc.getSampleKey()) % 12 + 12) % 12;
        if (shift > 6) shift -= 12;
        keyTo.addItem (juce::String (analysis::keyName (k, minor)) + "   " + analysis::wheelCode (k, minor) + "   "
                           + (shift > 0 ? "+" : "") + juce::String (shift),
                       k + 1);
    }
    keyTo.setSelectedId (s ? proc.getTargetKey() + 1 : 0, juce::dontSendNotification);
    if (s == nullptr)
        keyTo.setText ("-", juce::dontSendNotification);
    keyTo.setEnabled (s != nullptr);

    const bool bpmUnsure = s && ! proc.isBpmFromUser() && proc.getBpmConfidence() < 0.4f;
    const bool keyUnsure = s && ! proc.isKeyFromUser() && proc.getKeyConfidence() < 0.4f;
    bpmFrom.setText (s ? juce::String (proc.getSampleBpm(), 1) + (bpmUnsure ? "?" : "") : "-", juce::dontSendNotification);
    bpmFrom.setColour (juce::Label::textColourId, bpmUnsure ? warn : text);
    if (keyUnsure)
        keyFrom.setText (keyFrom.getText() + "?", juce::dontSendNotification);
    keyFrom.setColour (juce::Label::textColourId, keyUnsure ? warn : text);
    keyFrom.setTooltip (s ? "Detected key" + juce::String (keyUnsure ? " (low confidence)" : "") + ". Click to correct it."
                          : juce::String ("Detected key"));

    bpmTo.setText (s ? juce::String (proc.getTargetBpm(), 1) : "-", juce::dontSendNotification);
    updateDynamic();

    for (auto& b : { &keyDown, &keyUp, &halfBtn, &doubleBtn, &tapBtn, &pitchTimeBtn })
        b->setEnabled (s != nullptr);
}

void AnalysisBar::updateDynamic()
{
    const int mode = (int) proc.apvts.getRawParameterValue ("tempoMode")->load();
    bpmTo.setVisible (mode != 2);
    manualTempo.setVisible (mode == 2);
    if (proc.hasSample())
    {
        const auto target = juce::String (proc.getTargetBpm(), 1);
        if (bpmTo.getText() != target)
            bpmTo.setText (target, juce::dontSendNotification);
    }

    juce::String status;
    if (! proc.hasSample())
        status = "";
    else if (proc.isRendering() || proc.isDraft())
        status = "rendering...";
    else if (mode == 1 && proc.getHostBpm() <= 0.0)
        status = "no host tempo";
    if (renderLabel.getText() != status)
        renderLabel.setText (status, juce::dontSendNotification);

    if (proc.hasSample())
    {
        const int target = proc.getTargetKey() + 1;
        if (keyTo.getSelectedId() != target)
            keyTo.setSelectedId (target, juce::dontSendNotification);
    }
}

void AnalysisBar::mouseDown (const juce::MouseEvent& e)
{
    if (! proc.hasSample())
        return;
    if (e.eventComponent == &keyFrom)
        showKeyMenu();
    else if (e.eventComponent == &bpmFrom && e.getNumberOfClicks() == 1)
        showBpmMenu();
}

void AnalysisBar::showBpmMenu()
{
    const auto* s = proc.getSample();
    if (s == nullptr)
        return;
    juce::PopupMenu m;
    m.addSectionHeader (proc.isRefinedFromStems() ? "Detected (from stems)" : "Detected");
    const double cur = proc.getSampleBpm();
    std::vector<double> values;
    for (const auto& c : s->analysis.tempoCandidates)
    {
        values.push_back (c.bpm);
        m.addItem ((int) values.size(),
                   juce::String (c.bpm, 1) + " BPM"
                       + (values.size() == 1 ? "  (best)" : "  (" + juce::String (juce::roundToInt (c.score * 100.0f)) + "%)"),
                   true, std::abs (c.bpm - cur) < 0.05);
    }
    m.addSeparator();
    static const double factors[] = { 0.5, 2.0, 2.0 / 3.0, 1.5 };
    static const char* const factorLabels[] = { "Half", "Double", "Two thirds", "Three halves" };
    for (int i = 0; i < 4; ++i)
    {
        const double f = factors[i];
        values.push_back (cur * f);
        m.addItem ((int) values.size(), juce::String (factorLabels[i]) + " (" + juce::String (cur * f, 1) + ")");
    }
    m.addSeparator();
    m.addItem (1000, "Type a value...");
    m.addItem (1001, "Tap tempo (use the TAP button)", false);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (bpmFrom), [this, values] (int r) {
        if (r == 1000)
            bpmFrom.showEditor();
        else if (r > 0 && r <= (int) values.size())
            proc.setSampleBpm (values[(size_t) r - 1]);
        refresh();
        if (onChanged) onChanged();
    });
}

void AnalysisBar::showKeyMenu()
{
    const auto* s = proc.getSample();
    if (s == nullptr)
        return;
    juce::PopupMenu m;
    m.addSectionHeader (proc.isRefinedFromStems() ? "Detected (from stems)" : "Detected");
    std::vector<std::pair<int, bool>> keys;
    for (const auto& c : s->analysis.keyCandidates)
    {
        keys.push_back ({ c.key, c.minor });
        m.addItem ((int) keys.size(),
                   juce::String (analysis::keyName (c.key, c.minor)) + "  " + analysis::wheelCode (c.key, c.minor)
                       + (keys.size() == 1 ? "  (best)" : "  (" + juce::String (juce::roundToInt (c.score * 100.0f)) + "%)"),
                   true, proc.getSampleKey() == c.key && proc.isSampleMinor() == c.minor);
    }
    const int rel = proc.isSampleMinor() ? (proc.getSampleKey() + 3) % 12 : (proc.getSampleKey() + 9) % 12;
    keys.push_back ({ rel, ! proc.isSampleMinor() });
    m.addSeparator();
    m.addItem ((int) keys.size(), juce::String ("Relative ") + (proc.isSampleMinor() ? "major: " : "minor: ")
                                     + analysis::keyName (rel, ! proc.isSampleMinor()));
    for (int minor = 0; minor < 2; ++minor)
    {
        juce::PopupMenu sub;
        for (int k = 0; k < 12; ++k)
            sub.addItem (500 + k + 12 * minor, analysis::keyName (k, minor == 1), true,
                         proc.getSampleKey() == k && proc.isSampleMinor() == (minor == 1));
        m.addSubMenu (minor ? "All minor keys" : "All major keys", sub);
    }
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (keyFrom), [this, keys] (int r) {
        if (r >= 500)
            proc.setSampleKey ((r - 500) % 12, r - 500 >= 12);
        else if (r > 0 && r <= (int) keys.size())
            proc.setSampleKey (keys[(size_t) r - 1].first, keys[(size_t) r - 1].second);
        refresh();
        if (onChanged) onChanged();
    });
}

void AnalysisBar::tap()
{
    const double now = juce::Time::getMillisecondCounterHiRes() / 1000.0;
    if (! taps.empty() && now - taps.back() > 2.0)
        taps.clear();
    taps.push_back (now);
    if (taps.size() > 9)
        taps.erase (taps.begin());
    if (taps.size() >= 4 && proc.hasSample())
    {
        const double n = (double) taps.size();
        double sx = 0, sy = 0, sxx = 0, sxy = 0;
        for (size_t i = 0; i < taps.size(); ++i)
        {
            sx += (double) i; sy += taps[i]; sxx += (double) i * i; sxy += (double) i * taps[i];
        }
        const double period = (n * sxy - sx * sy) / (n * sxx - sx * sx);
        if (period > 0.15 && period < 3.0)
        {
            double bpm = 60.0 / period;
            for (const auto& c : proc.getSample()->analysis.tempoCandidates)
                if (std::abs (c.bpm - bpm) / bpm < 0.03)
                    bpm = c.bpm;
            proc.setSampleBpm (bpm);
            refresh();
            if (onChanged) onChanged();
        }
    }
    tapBtn.setButtonText ("TAP " + juce::String ((int) taps.size()));
}

void AnalysisBar::setTargetKey (int key)
{
    int shift = ((key - proc.getSampleKey()) % 12 + 12) % 12;
    if (shift > 6)
        shift -= 12;
    auto* prm = proc.apvts.getParameter ("keyShift");
    prm->setValueNotifyingHost (prm->convertTo0to1 ((float) shift));
    if (onChanged) onChanged();
}
} // namespace ui
