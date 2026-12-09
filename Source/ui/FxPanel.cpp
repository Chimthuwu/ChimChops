#include "FxPanel.h"

using namespace chop;

namespace ui
{
namespace
{
constexpr double kCurveRate = 48000.0;
constexpr float kMinHz = 20.0f, kMaxHz = 20000.0f, kRangeDb = 18.0f;
constexpr int kHit = 14;

float xForHz (float hz, juce::Rectangle<float> r)
{
    return r.getX() + r.getWidth() * std::log (hz / kMinHz) / std::log (kMaxHz / kMinHz);
}
float hzForX (float x, juce::Rectangle<float> r)
{
    return kMinHz * std::pow (kMaxHz / kMinHz, juce::jlimit (0.0f, 1.0f, (x - r.getX()) / juce::jmax (1.0f, r.getWidth())));
}
float yForDb (float db, juce::Rectangle<float> r) { return r.getCentreY() - db / kRangeDb * r.getHeight() * 0.5f; }
float dbForY (float y, juce::Rectangle<float> r) { return (r.getCentreY() - y) / (r.getHeight() * 0.5f) * kRangeDb; }

const char* bandNames[kEqBands] = { "LOW", "LOW-MID", "MID", "HIGH-MID", "HIGH" };
} // namespace

// The EQ drawn as a response curve with one draggable node per band. Drag: frequency and gain.
// Mouse wheel over a node: bandwidth. Double-click a node: flatten that band.
class FxPanel::EqCurve : public juce::Component
{
public:
    explicit EqCurve (FxPanel& o) : owner (o) { setWantsKeyboardFocus (false); }

    void setFx (const PadFx& f) { fx = f; repaint(); }
    std::function<void (int band, float freq, float gain)> onNodeMoved;
    std::function<void (int band, float q)> onQChanged;
    std::function<void (int band)> onReset;

    void paint (juce::Graphics& g) override
    {
        const auto r = plot();
        auto& th = owner.proc.theme;
        g.setColour (surfaceSunken);
        g.fillRoundedRectangle (getLocalBounds().toFloat(), 5.0f);
        g.setColour (lineSoft);
        g.drawRoundedRectangle (getLocalBounds().toFloat().reduced (0.5f), 5.0f, 1.0f);

        g.setFont (font (textCaption));
        for (float db : { -12.0f, -6.0f, 0.0f, 6.0f, 12.0f })
        {
            const float y = yForDb (db, r);
            g.setColour (db == 0.0f ? dim.withAlpha (0.55f) : lineSoft);
            g.drawHorizontalLine ((int) y, r.getX(), r.getRight());
            g.setColour (dim);
            g.drawText ((db > 0 ? "+" : "") + juce::String ((int) db), (int) r.getX() - 30, (int) y - 7, 26, 14, juce::Justification::centredRight, false);
        }
        for (float hz : { 50.0f, 100.0f, 200.0f, 500.0f, 1000.0f, 2000.0f, 5000.0f, 10000.0f })
        {
            const float x = xForHz (hz, r);
            g.setColour (lineSoft);
            g.drawVerticalLine ((int) x, r.getY(), r.getBottom());
            if (hz == 100.0f || hz == 1000.0f || hz == 10000.0f)
            {
                g.setColour (dim);
                g.drawText (hz >= 1000.0f ? juce::String ((int) (hz / 1000)) + "k" : juce::String ((int) hz), (int) x - 16, (int) r.getBottom() + 3, 32, 13,
                            juce::Justification::centred, false);
            }
        }

        juce::Path curvePath, fill;
        const int w = juce::jmax (2, (int) r.getWidth());
        for (int px = 0; px <= w; ++px)
        {
            const float x = r.getX() + (float) px;
            const double db = eqResponseDb (fx, hzForX (x, r), kCurveRate);
            const float y = yForDb (juce::jlimit (-kRangeDb, kRangeDb, (float) db), r);
            if (px == 0) { curvePath.startNewSubPath (x, y); fill.startNewSubPath (x, r.getCentreY()); fill.lineTo (x, y); }
            else { curvePath.lineTo (x, y); fill.lineTo (x, y); }
        }
        fill.lineTo (r.getRight(), r.getCentreY());
        fill.closeSubPath();
        g.setColour (th.accent().withAlpha (0.14f));
        g.fillPath (fill);
        g.setColour (th.accent());
        g.strokePath (curvePath, juce::PathStrokeType (2.0f));

        for (int b = 0; b < kEqBands; ++b)
        {
            const auto c = node (b);
            const bool on = std::abs (fx.eqGain[(size_t) b]) > 0.05f;
            const bool hot = b == hover || b == drag;
            g.setColour (th.accent().withAlpha (hot ? 0.35f : 0.0f));
            g.fillEllipse (c.x - 11, c.y - 11, 22, 22);
            g.setColour (on ? th.accent() : surfaceRaised);
            g.fillEllipse (c.x - 6, c.y - 6, 12, 12);
            g.setColour (on ? juce::Colours::white.withAlpha (0.9f) : th.accent());
            g.drawEllipse (c.x - 6, c.y - 6, 12, 12, 1.5f);
            g.setColour (text);
            g.setFont (font (textCaption, true));
            g.drawText (juce::String (b + 1), (int) c.x - 8, (int) c.y - 24, 16, 13, juce::Justification::centred, false);
        }

        const int b = drag >= 0 ? drag : hover;
        if (b >= 0)
        {
            const auto hz = fx.eqFreq[(size_t) b];
            g.setColour (textMid);
            g.setFont (font (textSmall, true));
            g.drawText (juce::String (bandNames[b]) + "   " + (hz >= 1000.0f ? juce::String (hz / 1000.0f, 2) + " kHz" : juce::String ((int) hz) + " Hz")
                            + "   " + (fx.eqGain[(size_t) b] > 0 ? "+" : "") + juce::String (fx.eqGain[(size_t) b], 1) + " dB   Q " + juce::String (fx.eqQ[(size_t) b], 2),
                        getLocalBounds().removeFromTop (20).reduced (36, 3), juce::Justification::centredLeft, false);
        }
        else
        {
            g.setColour (dim);
            g.setFont (font (textSmall));
            g.drawText ("Drag a point: frequency and gain.  Wheel: bandwidth.  Double-click: flatten.",
                        getLocalBounds().removeFromTop (20).reduced (36, 3), juce::Justification::centredLeft, false);
        }
    }

    void mouseMove (const juce::MouseEvent& e) override { setHover (nearest (e.position)); }
    void mouseExit (const juce::MouseEvent&) override { setHover (-1); }
    void mouseDown (const juce::MouseEvent& e) override
    {
        drag = nearest (e.position);
        if (drag >= 0 && e.getNumberOfClicks() > 1 && onReset)
        {
            onReset (drag);
            drag = -1;
        }
        repaint();
    }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (drag < 0 || ! onNodeMoved)
            return;
        const auto r = plot();
        const float hz = hzForX (e.position.x, r);
        const float db = juce::jlimit (-kRangeDb, kRangeDb, dbForY (e.position.y, r));
        onNodeMoved (drag, hz, std::round (db * 10.0f) / 10.0f);
    }
    void mouseUp (const juce::MouseEvent&) override { drag = -1; repaint(); }
    void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w) override
    {
        const int b = nearest (e.position);
        if (b >= 0 && onQChanged)
            onQChanged (b, fx.eqQ[(size_t) b] * (w.deltaY > 0 ? 1.12f : 1.0f / 1.12f));
    }

private:
    juce::Rectangle<float> plot() const { return getLocalBounds().toFloat().withTrimmedLeft (36).withTrimmedRight (14).withTrimmedTop (24).withTrimmedBottom (20); }
    juce::Point<float> node (int b) const
    {
        const auto r = plot();
        return { xForHz (fx.eqFreq[(size_t) b], r), yForDb (fx.eqGain[(size_t) b], r) };
    }
    int nearest (juce::Point<float> p) const
    {
        int best = -1;
        float bestD = (float) kHit * kHit;
        for (int b = 0; b < kEqBands; ++b)
        {
            const float d = node (b).getDistanceSquaredFrom (p);
            if (d <= bestD) { bestD = d; best = b; }
        }
        return best;
    }
    void setHover (int b) { if (b != hover) { hover = b; repaint(); } }

    FxPanel& owner;
    PadFx fx;
    int hover = -1, drag = -1;
};

FxPanel::FxPanel (FlayrChopProcessor& p) : proc (p)
{
    addAndMakeVisible (title);
    title.setFont (font (textValue, true));
    title.setColour (juce::Label::textColourId, text);
    addAndMakeVisible (info);
    info.setFont (font (textSmall));
    info.setColour (juce::Label::textColourId, dim);

    curve = std::make_unique<EqCurve> (*this);
    addAndMakeVisible (*curve);
    curve->onNodeMoved = [this] (int b, float hz, float db) {
        editFx ([=] (PadFx& f) { f.eqFreq[(size_t) b] = hz; f.eqGain[(size_t) b] = db; }, "Pad EQ");
    };
    curve->onQChanged = [this] (int b, float q) { editFx ([=] (PadFx& f) { f.eqQ[(size_t) b] = q; }, "Pad EQ bandwidth"); };
    curve->onReset = [this] (int b) {
        editFx ([=] (PadFx& f) {
            const PadFx d;
            f.eqFreq[(size_t) b] = d.eqFreq[(size_t) b];
            f.eqGain[(size_t) b] = 0.0f;
            f.eqQ[(size_t) b] = d.eqQ[(size_t) b];
        }, "Flatten EQ band");
    };

    addAndMakeVisible (outLabel);
    outLabel.setText ("OUTPUT", juce::dontSendNotification);
    outLabel.setFont (font (textCaption, true));
    outLabel.setColour (juce::Label::textColourId, dim);
    addAndMakeVisible (outSelect);
    outSelect.addItem ("Main (1-2)", 1);
    for (int i = 2; i <= kMaxOutputBuses; ++i)
        outSelect.addItem ("Out " + juce::String (i) + "  (" + juce::String (2 * i - 1) + "-" + juce::String (2 * i) + ")", i);
    outSelect.setTooltip ("Route this pad to its own stereo output so your DAW can mix it on a separate channel. "
                          "Enable the extra outputs in the host first.");
    outSelect.onChange = [this] {
        if (updating || outSelect.getSelectedId() <= 0)
            return;
        const int o = outSelect.getSelectedId() - 1;
        editFx ([o] (PadFx& f) { f.out = o; }, "Pad output");
    };

    addAndMakeVisible (resetEq);
    resetEq.onClick = [this] {
        editFx ([] (PadFx& f) { const PadFx d; f.eqFreq = d.eqFreq; f.eqGain = d.eqGain; f.eqQ = d.eqQ; }, "Reset EQ");
    };
    addAndMakeVisible (resetFx);
    resetFx.onClick = [this] {
        editFx ([] (PadFx& f) {
            const PadFx d;
            f.drive = d.drive; f.crush = d.crush; f.chorus = d.chorus;
            f.delayMix = d.delayMix; f.delayMs = d.delayMs; f.delayFeedback = d.delayFeedback;
            f.reverbMix = d.reverbMix; f.reverbSize = d.reverbSize;
        }, "Reset effects");
    };

    setupKnob (drive, "DRIVE", 0.0, 1.0, 0.01);
    drive.slider.onValueChange = [this] { editFx ([this] (PadFx& f) { f.drive = (float) drive.slider.getValue(); }, "Pad drive"); };
    setupKnob (crush, "CRUSH", 0.0, 1.0, 0.01);
    crush.slider.onValueChange = [this] { editFx ([this] (PadFx& f) { f.crush = (float) crush.slider.getValue(); }, "Pad crush"); };
    setupKnob (chorus, "CHORUS", 0.0, 1.0, 0.01);
    chorus.slider.onValueChange = [this] { editFx ([this] (PadFx& f) { f.chorus = (float) chorus.slider.getValue(); }, "Pad chorus"); };
    setupKnob (delayMix, "DELAY", 0.0, 1.0, 0.01);
    delayMix.slider.onValueChange = [this] { editFx ([this] (PadFx& f) { f.delayMix = (float) delayMix.slider.getValue(); }, "Pad delay"); };
    setupKnob (delayTime, "TIME", PadFx::delayMinMs, PadFx::delayMaxMs, 1.0, " ms");
    delayTime.slider.setSkewFactorFromMidPoint (250.0);
    delayTime.slider.onValueChange = [this] { editFx ([this] (PadFx& f) { f.delayMs = (float) delayTime.slider.getValue(); }, "Pad delay time"); };
    setupKnob (delayFeedback, "FEEDBACK", 0.0, 0.9, 0.01);
    delayFeedback.slider.onValueChange = [this] { editFx ([this] (PadFx& f) { f.delayFeedback = (float) delayFeedback.slider.getValue(); }, "Pad delay feedback"); };
    setupKnob (reverbMix, "REVERB", 0.0, 1.0, 0.01);
    reverbMix.slider.onValueChange = [this] { editFx ([this] (PadFx& f) { f.reverbMix = (float) reverbMix.slider.getValue(); }, "Pad reverb"); };
    setupKnob (reverbSize, "SIZE", 0.0, 1.0, 0.01);
    reverbSize.slider.onValueChange = [this] { editFx ([this] (PadFx& f) { f.reverbSize = (float) reverbSize.slider.getValue(); }, "Pad reverb size"); };
}

FxPanel::~FxPanel() = default;

void FxPanel::setupKnob (Knob& k, const juce::String& name, double lo, double hi, double step, const juce::String& suffix)
{
    addAndMakeVisible (k.slider);
    k.slider.setTitle (name.toLowerCase());
    k.slider.setRange (lo, hi, step);
    k.slider.setTextValueSuffix (suffix);
    k.slider.setDoubleClickReturnValue (true, lo);
    k.slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 80, 16);
    k.slider.setColour (juce::Slider::textBoxTextColourId, textMid);
    if (suffix.isEmpty())
        k.slider.textFromValueFunction = [] (double v) { return juce::String (juce::roundToInt (v * 100.0)) + "%"; };
    k.slider.updateText();
    addAndMakeVisible (k.label);
    k.label.setText (name, juce::dontSendNotification);
    k.label.setFont (font (textCaption + 0.5f, true));
    k.label.setColour (juce::Label::textColourId, dim);
    k.label.setJustificationType (juce::Justification::centred);
}

void FxPanel::editFx (const std::function<void (PadFx&)>& fn, const juce::String& editName)
{
    if (updating)
        return;
    auto selection = proc.getSelection();
    if (selection.empty())
        selection.push_back (proc.selectedPad);
    proc.updatePads (selection, [fn] (Pad& p) { fn (p.fx); p.fx.sanitise(); }, editName);
    refresh();
    if (onChanged)
        onChanged();
}

void FxPanel::refresh()
{
    const juce::ScopedValueSetter<bool> guard (updating, true);
    const auto sel = proc.getSelection();
    const int i = proc.selectedPad;
    const auto p = proc.getPad (i);
    const auto& fx = p.fx;

    title.setText (sel.size() > 1 ? juce::String ((int) sel.size()) + " PADS" : "PAD " + padLabel (i), juce::dontSendNotification);
    juce::String state = fx.active() ? juce::String (fx.eqActive() ? "EQ" : "") + (fx.eqActive() && fx.fxActive() ? " + " : "") + (fx.fxActive() ? "Effects" : "")
                                     : juce::String ("Clean: no EQ or effects, no extra CPU");
    info.setText (state + (fx.out > 0 ? "   /   Output " + juce::String (fx.out + 1) : juce::String()) + (sel.size() > 1 ? "   /   edits apply to all selected pads" : ""),
                  juce::dontSendNotification);

    curve->setFx (fx);
    outSelect.setSelectedId (fx.out + 1, juce::dontSendNotification);
    drive.slider.setValue (fx.drive, juce::dontSendNotification);
    crush.slider.setValue (fx.crush, juce::dontSendNotification);
    chorus.slider.setValue (fx.chorus, juce::dontSendNotification);
    delayMix.slider.setValue (fx.delayMix, juce::dontSendNotification);
    delayTime.slider.setValue (fx.delayMs, juce::dontSendNotification);
    delayFeedback.slider.setValue (fx.delayFeedback, juce::dontSendNotification);
    reverbMix.slider.setValue (fx.reverbMix, juce::dontSendNotification);
    reverbSize.slider.setValue (fx.reverbSize, juce::dontSendNotification);
    repaint();
}

int FxPanel::minimumHeight() { return 330; }

void FxPanel::resized()
{
    auto r = getLocalBounds().reduced (14, 10);
    auto header = r.removeFromTop (26);
    title.setBounds (header.removeFromLeft (110));
    info.setBounds (header);
    r.removeFromTop (8);

    // The EQ takes the larger share; the effects get a 4 x 2 knob grid beside it.
    const int fxWidth = juce::jlimit (300, 520, r.getWidth() * 42 / 100);
    fxArea = r.removeFromRight (fxWidth);
    r.removeFromRight (14);

    auto bottom = r.removeFromBottom (30);
    r.removeFromBottom (8);
    curve->setBounds (r);
    outLabel.setBounds (bottom.removeFromLeft (58));
    outSelect.setBounds (bottom.removeFromLeft (170).reduced (0, 2));
    resetEq.setBounds (bottom.removeFromRight (92).reduced (0, 2));

    auto f = fxArea;
    auto footer = f.removeFromBottom (30);
    resetFx.setBounds (footer.removeFromRight (92).reduced (0, 2));
    f.removeFromBottom (8);
    const int cols = 4, rows = 2;
    const int cw = f.getWidth() / cols, ch = f.getHeight() / rows;
    Knob* knobs[] = { &drive, &crush, &chorus, &delayMix, &delayTime, &delayFeedback, &reverbMix, &reverbSize };
    // Row 1: drive, crush, chorus + delay amount. Row 2: delay time, feedback, reverb amount, size.
    for (int n = 0; n < 8; ++n)
    {
        auto c = juce::Rectangle<int> (f.getX() + (n % cols) * cw, f.getY() + (n / cols) * ch, cw, ch).reduced (3, 2);
        knobs[n]->label.setBounds (c.removeFromTop (16));
        knobs[n]->slider.setBounds (c);
    }
}

void FxPanel::paint (juce::Graphics& g)
{
    g.setColour (proc.theme.borderSoft());
    g.drawVerticalLine (fxArea.getX() - 8, (float) fxArea.getY(), (float) fxArea.getBottom());
}
} // namespace ui
