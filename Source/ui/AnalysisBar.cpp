#include "AnalysisBar.h"

using namespace chop;

namespace ui
{
AnalysisBar::AnalysisBar (FlayrChopProcessor& p) : proc (p)
{
    for (auto* l : { &keyFrom, &keyArrow, &bpmFrom, &bpmArrow, &bpmTo, &renderLabel })
        addAndMakeVisible (*l);

    keyFrom.setFont (monoFont (textValue, true));
    keyFrom.setColour (juce::Label::textColourId, text);
    keyFrom.setJustificationType (juce::Justification::centredLeft);
    keyFrom.setTooltip ("Detected key. Click to correct it.");
    keyFrom.addMouseListener (this, false);

    bpmFrom.setFont (monoFont (textValue, true));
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
    bpmTo.setFont (monoFont (textValue, true));
    bpmTo.setColour (juce::Label::textColourId, proc.theme.accent());
    bpmTo.setJustificationType (juce::Justification::centredLeft);
    renderLabel.setFont (font (9.5f, true));
    renderLabel.setColour (juce::Label::textColourId, warn);
    renderLabel.setJustificationType (juce::Justification::centredRight);
    renderLabel.setInterceptsMouseClicks (false, false);

    addAndMakeVisible (keyTo);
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
    auto r = getLocalBounds().reduced (12, 6);
    r.removeFromTop (14); // captions are painted above the controls
    const int keyW = juce::jmin (430, (int) (r.getWidth() * 0.45f));
    auto keyArea = r.removeFromLeft (keyW);
    r.removeFromLeft (18);
    auto tempoArea = r;

    keyFrom.setBounds (keyArea.removeFromLeft (58));
    keyArrow.setBounds (keyArea.removeFromLeft (18));
    keyTo.setBounds (keyArea.removeFromLeft (112).reduced (0, 3));
    keyArea.removeFromLeft (6);
    keyDown.setBounds (keyArea.removeFromLeft (26).reduced (1, 4));
    keyUp.setBounds (keyArea.removeFromLeft (26).reduced (1, 4));
    keyArea.removeFromLeft (6);
    formantBtn.setBounds (keyArea.removeFromLeft (juce::jmin (84, keyArea.getWidth())).reduced (0, 4));

    tempoMode.setBounds (tempoArea.removeFromLeft (96).reduced (0, 3));
    tempoArea.removeFromLeft (5);
    bpmFrom.setBounds (tempoArea.removeFromLeft (58));
    halfBtn.setBounds (tempoArea.removeFromLeft (30).reduced (1, 5));
    doubleBtn.setBounds (tempoArea.removeFromLeft (30).reduced (1, 5));
    tapBtn.setBounds (tempoArea.removeFromLeft (44).reduced (1, 5));
    bpmArrow.setBounds (tempoArea.removeFromLeft (18));
    auto target = tempoArea.removeFromLeft (76);
    bpmTo.setBounds (target);
    manualTempo.setBounds (target.reduced (0, 4));
    tempoArea.removeFromLeft (6);
    pitchTimeBtn.setBounds (tempoArea.removeFromRight (96).reduced (0, 3));

    // Top-right status, independent of the tempo-control geometry. A fixed readable width keeps it
    // from stretching across the bar or disappearing when the remaining tempo gap is narrow.
    constexpr int renderLabelWidth = 100;
    renderLabel.setBounds (getWidth() - renderLabelWidth - 12, 0, renderLabelWidth, 16);
}

void AnalysisBar::paint (juce::Graphics& g)
{
    drawPanel (g, getLocalBounds(), 8.0f);
    auto r = getLocalBounds().reduced (12, 6);
    const int keyW = juce::jmin (430, (int) (r.getWidth() * 0.45f));
    const int keyX = r.getX();
    const int tempoX = r.getX() + keyW + 18;

    g.setFont (font (textCaption, true));
    g.setColour (dim);
    g.drawText ("KEY", keyX, r.getY(), 60, 14, juce::Justification::left, false);
    g.drawText ("TEMPO", tempoX, r.getY(), 160, 14, juce::Justification::left, false);

    g.setColour (lineSoft);
    g.drawVerticalLine (keyX + keyW + 8, (float) r.getY(), (float) r.getBottom());

    // Source values are neutral; target values use the proc.theme.accent(), so they read as the destination.
    g.setColour (dim.withAlpha (0.8f));
    g.setFont (font (8.5f, false));
    g.drawText ("DETECTED", keyX + 58 - 2, r.getY(), 70, 12, juce::Justification::left, false);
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
    keyTo.setSelectedId (proc.getTargetKey() + 1, juce::dontSendNotification);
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
    if (proc.isRendering() || proc.isDraft())
        status = "rendering...";
    else if (mode == 1 && proc.getHostBpm() <= 0.0)
        status = "no host tempo";
    if (renderLabel.getText() != status)
        renderLabel.setText (status, juce::dontSendNotification);

    const int target = proc.getTargetKey() + 1;
    if (keyTo.getSelectedId() != target)
        keyTo.setSelectedId (target, juce::dontSendNotification);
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
