#include "EqEditor.h"

using namespace chop;

namespace ui
{
namespace
{
constexpr double kCurveRate = 48000.0;
constexpr float kMinHz = 20.0f, kMaxHz = 20000.0f, kRangeDb = 18.0f;
constexpr int kHit = 16;
constexpr int kTop = 38, kBottom = 26, kLeft = 40, kRight = 18;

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

const char* const bandNames[kEqBands] = { "LOW SHELF", "LOW-MID", "MID", "HIGH-MID", "HIGH SHELF" };
} // namespace

EqEditor::EqEditor (FlayrChopProcessor& p) : proc (p)
{
    addAndMakeVisible (resetBtn);
    resetBtn.setTooltip ("Flatten all five bands");
    resetBtn.onClick = [this] { if (onResetAll) onResetAll(); };
}

void EqEditor::setFx (const PadFx& f, const juce::String& newCaption)
{
    fx = f;
    caption = newCaption;
    repaint();
}

void EqEditor::resized()
{
    resetBtn.setBounds (getLocalBounds().removeFromTop (kTop).removeFromRight (92).reduced (0, 6).translated (-10, 0));
}

juce::Rectangle<float> EqEditor::plot() const
{
    return getLocalBounds().toFloat().withTrimmedLeft (kLeft).withTrimmedRight (kRight).withTrimmedTop (kTop).withTrimmedBottom (kBottom);
}

juce::Point<float> EqEditor::node (int b) const
{
    const auto r = plot();
    return { xForHz (fx.eqFreq[(size_t) b], r), yForDb (fx.eqGain[(size_t) b], r) };
}

int EqEditor::nearest (juce::Point<float> p) const
{
    int best = -1;
    float bestD = (float) kHit * kHit;
    for (int b = 0; b < kEqBands; ++b)
    {
        const float d = node (b).getDistanceSquaredFrom (p);
        if (d <= bestD)
        {
            bestD = d;
            best = b;
        }
    }
    return best;
}

void EqEditor::paint (juce::Graphics& g)
{
    const auto r = plot();
    const auto& th = proc.theme;

    g.setColour (surfaceSunken);
    g.fillRoundedRectangle (getLocalBounds().toFloat(), 5.0f);
    g.setColour (lineSoft);
    g.drawRoundedRectangle (getLocalBounds().toFloat().reduced (0.5f), 5.0f, 1.0f);

    g.setColour (text);
    g.setFont (font (textValue - 3.0f, true));
    g.drawText (caption, 14, 6, 220, 22, juce::Justification::centredLeft, false);

    g.setFont (font (textCaption));
    for (float db : { -12.0f, -6.0f, 0.0f, 6.0f, 12.0f })
    {
        const float y = yForDb (db, r);
        g.setColour (db == 0.0f ? dim.withAlpha (0.55f) : lineSoft);
        g.drawHorizontalLine ((int) y, r.getX(), r.getRight());
        g.setColour (dim);
        g.drawText ((db > 0 ? "+" : "") + juce::String ((int) db), (int) r.getX() - 34, (int) y - 7, 30, 14, juce::Justification::centredRight, false);
    }
    for (float hz : { 30.0f, 50.0f, 100.0f, 200.0f, 500.0f, 1000.0f, 2000.0f, 5000.0f, 10000.0f })
    {
        const float x = xForHz (hz, r);
        g.setColour (lineSoft);
        g.drawVerticalLine ((int) x, r.getY(), r.getBottom());
        if (hz == 100.0f || hz == 1000.0f || hz == 10000.0f || hz == 30.0f)
        {
            g.setColour (dim);
            g.drawText (hz >= 1000.0f ? juce::String ((int) (hz / 1000)) + "k" : juce::String ((int) hz), (int) x - 16, (int) r.getBottom() + 5, 32, 14,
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
        if (px == 0)
        {
            curvePath.startNewSubPath (x, y);
            fill.startNewSubPath (x, r.getCentreY());
            fill.lineTo (x, y);
        }
        else
        {
            curvePath.lineTo (x, y);
            fill.lineTo (x, y);
        }
    }
    fill.lineTo (r.getRight(), r.getCentreY());
    fill.closeSubPath();
    g.setColour (th.accent().withAlpha (0.14f));
    g.fillPath (fill);
    g.setColour (th.accent());
    g.strokePath (curvePath, juce::PathStrokeType (2.2f));

    for (int b = 0; b < kEqBands; ++b)
    {
        const auto c = node (b);
        const bool on = std::abs (fx.eqGain[(size_t) b]) > 0.05f;
        const bool hot = b == hover || b == drag;
        g.setColour (th.accent().withAlpha (hot ? 0.35f : 0.0f));
        g.fillEllipse (c.x - 13, c.y - 13, 26, 26);
        g.setColour (on ? th.accent() : surfaceRaised);
        g.fillEllipse (c.x - 7, c.y - 7, 14, 14);
        g.setColour (on ? juce::Colours::white.withAlpha (0.9f) : th.accent());
        g.drawEllipse (c.x - 7, c.y - 7, 14, 14, 1.6f);
        g.setColour (text);
        g.setFont (font (textSmall, true));
        g.drawText (juce::String (b + 1), (int) c.x - 8, (int) c.y - 27, 16, 14, juce::Justification::centred, false);
    }

    const int b = drag >= 0 ? drag : hover;
    auto info = getLocalBounds().removeFromTop (kTop).withTrimmedLeft (240).withTrimmedRight (110);
    g.setFont (font (textSmall, b >= 0));
    if (b >= 0)
    {
        const auto hz = fx.eqFreq[(size_t) b];
        g.setColour (textMid);
        g.drawText (juce::String (bandNames[b]) + "   " + (hz >= 1000.0f ? juce::String (hz / 1000.0f, 2) + " kHz" : juce::String ((int) hz) + " Hz")
                        + "   " + (fx.eqGain[(size_t) b] > 0 ? "+" : "") + juce::String (fx.eqGain[(size_t) b], 1) + " dB   Q " + juce::String (fx.eqQ[(size_t) b], 2),
                    info, juce::Justification::centredLeft, false);
    }
    else
    {
        g.setColour (dim);
        g.drawText ("Drag: frequency and gain   Wheel: bandwidth   Double-click: flatten", info, juce::Justification::centredLeft, false);
    }
}

void EqEditor::mouseMove (const juce::MouseEvent& e)
{
    const int b = nearest (e.position);
    if (b != hover)
    {
        hover = b;
        repaint();
    }
}

void EqEditor::mouseExit (const juce::MouseEvent&)
{
    if (hover != -1)
    {
        hover = -1;
        repaint();
    }
}

void EqEditor::mouseDown (const juce::MouseEvent& e)
{
    drag = nearest (e.position);
    if (drag >= 0 && e.getNumberOfClicks() > 1 && onBandReset)
    {
        onBandReset (drag);
        drag = -1;
    }
    repaint();
}

void EqEditor::mouseDrag (const juce::MouseEvent& e)
{
    if (drag < 0 || ! onNodeMoved)
        return;
    const auto r = plot();
    const float db = juce::jlimit (-kRangeDb, kRangeDb, dbForY (e.position.y, r));
    onNodeMoved (drag, hzForX (e.position.x, r), std::round (db * 10.0f) / 10.0f);
}

void EqEditor::mouseUp (const juce::MouseEvent&)
{
    drag = -1;
    repaint();
}

void EqEditor::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
{
    const int b = nearest (e.position);
    if (b >= 0 && onQChanged)
        onQChanged (b, fx.eqQ[(size_t) b] * (w.deltaY > 0 ? 1.12f : 1.0f / 1.12f));
}
} // namespace ui
