#pragma once

#include "Theme.h"
#include "PluginProcessor.h"

namespace ui
{
// The main work surface. Static content (waveform, grid, cues, selection) is rendered into a cached
// image; the 30 Hz timer only repaints the narrow columns where the playhead or a voice moved.
class Waveform : public juce::Component, private juce::Timer
{
public:
    explicit Waveform (FlayrChopProcessor&);
    ~Waveform() override;
    bool keyPressed (const juce::KeyPress&) override;

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    void mouseMagnify (const juce::MouseEvent&, float scale) override;

    void resetView();
    void clearRange();
    bool hasRange() const { return range.getLength() >= 0.005; }
    void assignRange (int pad);
    void zoomAround (double t, double factor);
    void clampView();

    // MIX draws the whole track; STEMS draws one lane per separated stem, from their own envelopes.
    void setStemView (bool shouldShowStems);
    bool isStemView() const { return stemView; }

    // The source, cues, selection or view changed: the cached static image is stale.
    void invalidateBase();
    void updateTransport (double seconds, const std::vector<std::pair<int, double>>& voices);

    double viewStart = 0.0, viewLen = 0.0;
    std::function<void()> onViewChanged, onSelectionChanged;
    std::function<int (juce::Point<int>)> findDropTarget;
    std::function<void (int)> onHoverPad;

private:
    void paintBase (juce::Graphics&);
    void drawCueFlags (juce::Graphics&, bool inBankPass);
    void repaintAt (double seconds, float halfWidth);
    void rebuildCacheIfNeeded();
    void showMenu (double, int target, bool atPointer);
    void audition (int pad);
    void timerCallback() override;

    double timeAt (float x) const;
    float xAt (double t) const;
    int flagAt (juce::Point<float>) const;
    int endHandleAt (juce::Point<float>) const;

    FlayrChopProcessor& proc;
    int draggingPad = -1, draggingEnd = -1, copyingPad = -1, auditionPad = -1;
    bool creating = false, movedSinceDown = false, selectingRange = false;
    double dragTime = 0.0, downTime = 0.0, rangeAnchor = -1.0;
    juce::Range<double> range;
    int hoverFlag = -1;
    bool stemView = false;

    juce::Image base;
    bool baseValid = false;
    double dynamicTransport = -1.0;
    std::vector<std::pair<int, double>> dynamicVoices;
};

// Whole-track navigation strip. Like the waveform, it caches its static image and only repaints the
// playhead / voice columns as they move.
class Overview : public juce::Component
{
public:
    Overview (FlayrChopProcessor& p, Waveform& w) : proc (p), wave (w) {}
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent& e) override { moveTo (e.position.x); }
    void mouseDrag (const juce::MouseEvent& e) override { moveTo (e.position.x); }

    void invalidateBase();
    void updateTransport (double seconds, const std::vector<std::pair<int, double>>& voices);

private:
    void paintBase (juce::Graphics&);
    void moveTo (float x);
    void repaintAt (double seconds, float halfWidth);

    FlayrChopProcessor& proc;
    Waveform& wave;
    juce::Image base;
    bool baseValid = false;
    double dynamicTransport = -1.0;
    std::vector<std::pair<int, double>> dynamicVoices;
};
} // namespace ui
