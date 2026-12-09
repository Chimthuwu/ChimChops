#pragma once

#include "Theme.h"
#include "PluginProcessor.h"

namespace ui
{
// A 5-band parametric EQ drawn as a response curve with one draggable point per band. It takes the
// place of the pad grid while a pad's FX are open. Drag: frequency and gain. Mouse wheel over a
// point: bandwidth. Double-click a point: flatten that band.
class EqEditor : public juce::Component
{
public:
    explicit EqEditor (FlayrChopProcessor&);

    void paint (juce::Graphics&) override;
    void resized() override;

    void setFx (const chop::PadFx&, const juce::String& caption);

    std::function<void (int band, float freq, float gainDb)> onNodeMoved;
    std::function<void (int band, float q)> onQChanged;
    std::function<void (int band)> onBandReset;
    std::function<void()> onResetAll;

    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

private:
    juce::Rectangle<float> plot() const;
    juce::Point<float> node (int band) const;
    int nearest (juce::Point<float>) const;

    FlayrChopProcessor& proc;
    chop::PadFx fx;
    juce::String caption;
    juce::TextButton resetBtn { "RESET EQ" };
    int hover = -1, drag = -1;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (EqEditor)
};
} // namespace ui
