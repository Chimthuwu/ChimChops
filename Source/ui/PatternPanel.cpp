#include "PatternPanel.h"

using namespace chop;

namespace ui
{
namespace
{
constexpr int sideWidthMin = 210, sideWidthMax = 300;
constexpr int tileCols = 4;
constexpr int stepStripHeight = 12;
constexpr int panelGap = 8;

int sideWidth (int width) { return juce::jlimit (sideWidthMin, sideWidthMax, width * 28 / 100); }
} // namespace

//==============================================================================
class PatternPanel::Tile : public juce::Component
{
public:
    Tile (FlayrChopProcessor& p, int index) : proc (p), idx (index)
    {
        setTitle (juce::String (builtInPatterns()[(size_t) index].name) + " pattern");
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
        setWantsKeyboardFocus (false);
    }

    std::function<void (int)> onClick;

    void paint (juce::Graphics& g) override
    {
        const auto& pat = builtInPatterns()[(size_t) idx];
        const bool selected = proc.getPattern() == idx;
        const bool running = selected && proc.isPatternRunning();
        const auto& theme = proc.theme;
        const auto b = getLocalBounds().toFloat().reduced (2.0f);

        if (running && theme.glow() > 0.01f)
        {
            g.setColour (theme.accent().withAlpha (0.10f * theme.glow()));
            g.fillRoundedRectangle (b.expanded (1.5f), 7.0f);
        }
        g.setColour (isMouseOver() ? surfaceRaised.brighter (0.05f) : surfaceRaised);
        g.fillRoundedRectangle (b, 6.0f);
        g.setColour (selected ? theme.accent() : theme.border());
        g.drawRoundedRectangle (b.reduced (0.5f), 6.0f, selected ? 2.0f : 1.0f);

        auto inner = b.reduced (9.0f, 6.0f);
        auto head = inner.removeFromTop (16.0f);
        g.setColour (selected ? text : textMid);
        g.setFont (font (12.5f, true));
        g.drawText (pat.name, head, juce::Justification::centredLeft, true);
        g.setColour (dim);
        g.setFont (font (9.5f, true));
        g.drawText (pat.group, head, juce::Justification::centredRight, false);

        // The rhythm itself: one bar per step event, taller for louder, coloured by its role.
        auto roll = inner.withTrimmedTop (3.0f);
        const float stepW = roll.getWidth() / (float) pat.steps;
        for (int i = 0; i < pat.count; ++i)
        {
            const auto& e = pat.events[(size_t) i];
            const float h = juce::jmax (2.0f, roll.getHeight() * (0.25f + 0.75f * (float) e.velocity / 127.0f));
            juce::Colour c = e.slot < 0 ? theme.accent() : theme.padColour (e.slot * 3 + 1);
            g.setColour (c.withAlpha (selected ? 0.95f : 0.6f));
            const float x = roll.getX() + (float) e.step * stepW;
            g.fillRoundedRectangle (x + 0.5f, roll.getBottom() - h, juce::jmax (1.5f, stepW - 1.5f), h, 1.0f);
        }
        // Beat ticks under the bars.
        g.setColour (dim.withAlpha (0.35f));
        for (int s = 0; s < pat.steps; s += 4)
            g.fillRect (roll.getX() + (float) s * stepW, roll.getBottom() + 1.0f, 1.0f, 2.0f);
    }

    void mouseUp (const juce::MouseEvent& e) override
    {
        if (e.mouseWasClicked() && getLocalBounds().contains (e.getPosition()) && onClick)
            onClick (idx);
    }
    void mouseEnter (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override { repaint(); }

private:
    FlayrChopProcessor& proc;
    int idx;
};

//==============================================================================
class PatternPanel::DragChip : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit DragChip (FlayrChopProcessor& p) : proc (p)
    {
        setTitle ("Drag the pattern into your piano roll");
        setTooltip ("Drag this into your DAW's piano roll or a MIDI track: the pattern as MIDI notes on the pads' keys");
        setMouseCursor (juce::MouseCursor::DraggingHandCursor);
    }

    std::function<void()> onDrag;

    void paint (juce::Graphics& g) override
    {
        const auto& theme = proc.theme;
        const bool ready = ! proc.getPatternSources().empty();
        const auto b = getLocalBounds().toFloat().reduced (1.0f);
        g.setColour (theme.panel().brighter (ready && isMouseOver() ? 0.10f : 0.05f));
        g.fillRoundedRectangle (b, 7.0f);
        // A dashed outline reads as "pick this up".
        juce::Path outline;
        outline.addRoundedRectangle (b.reduced (0.5f), 7.0f);
        juce::Path dashed;
        const float dashes[] = { 4.0f, 3.0f };
        juce::PathStrokeType (1.2f).createDashedStroke (dashed, outline, dashes, 2);
        g.setColour (ready ? theme.accent().withAlpha (0.8f) : theme.border());
        g.fillPath (dashed);

        g.setColour (ready ? text : dim);
        g.setFont (font (12.0f, true));
        auto r = getLocalBounds().reduced (10, 6);
        g.drawText ("DRAG MIDI", r.removeFromTop (r.getHeight() / 2 + 4), juce::Justification::centredBottom, false);
        g.setColour (dim);
        g.setFont (font (10.0f));
        g.drawText (ready ? "into the piano roll" : "choose pads first", r, juce::Justification::centredTop, false);
    }

    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (! dragging && e.getDistanceFromDragStart() > 5 && ! proc.getPatternSources().empty())
        {
            dragging = true;
            if (onDrag)
                onDrag();
        }
    }
    void mouseUp (const juce::MouseEvent&) override { dragging = false; }
    void mouseEnter (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override { repaint(); }

private:
    FlayrChopProcessor& proc;
    bool dragging = false;
};

//==============================================================================
PatternPanel::PatternPanel (FlayrChopProcessor& p) : proc (p)
{
    for (int i = 0; i < (int) builtInPatterns().size(); ++i)
    {
        auto tile = std::make_unique<Tile> (proc, i);
        tile->onClick = [this] (int index) { choose (index); };
        addAndMakeVisible (*tile);
        tiles.push_back (std::move (tile));
    }

    addAndMakeVisible (runBtn);
    runBtn.getProperties().set ("primary", true);
    runBtn.setClickingTogglesState (false);
    runBtn.setTooltip ("Start or stop the pattern. It follows the host tempo and position when the host is playing.");
    runBtn.onClick = [this] {
        proc.setPatternRunning (! proc.isPatternRunning());
        refresh();
        if (onChanged) onChanged();
    };

    for (auto* l : { &rateLabel, &gateLabel })
    {
        addAndMakeVisible (*l);
        l->setFont (font (11.0f, true));
        l->setColour (juce::Label::textColourId, dim);
    }
    rateLabel.setText ("RATE", juce::dontSendNotification);
    gateLabel.setText ("GATE", juce::dontSendNotification);

    addAndMakeVisible (rate);
    for (int i = 0; i < (int) patternRates().size(); ++i)
        rate.addItem (patternRates()[(size_t) i].name, i + 1);
    rate.setSelectedId (proc.getPatternRate() + 1, juce::dontSendNotification);
    rate.setTooltip ("Step length");
    rate.onChange = [this] {
        proc.setPatternRate (rate.getSelectedId() - 1);
        if (onChanged) onChanged();
    };

    addAndMakeVisible (gate);
    gate.setRange (10.0, 100.0, 1.0);
    gate.setValue (proc.getPatternGate() * 100.0, juce::dontSendNotification);
    gate.setTextValueSuffix (" %");
    gate.setTextBoxStyle (juce::Slider::TextBoxRight, false, 56, 22);
    gate.setDoubleClickReturnValue (true, 80.0);
    gate.setTooltip ("How much of each step a note is held");
    gate.onValueChange = [this] { proc.setPatternGate ((float) gate.getValue() / 100.0f); };

    chip = std::make_unique<DragChip> (proc);
    chip->onDrag = [this] { if (onDragOut) onDragOut(); };
    addAndMakeVisible (*chip);
}

PatternPanel::~PatternPanel() = default;

int PatternPanel::minimumHeight()
{
    return 4 * 52 + 3 * 4 + stepStripHeight + 22 + 14; // four rows of tiles, the step strip and the title
}

void PatternPanel::choose (int index)
{
    // Pushing a tile starts it; pushing the playing one again stops it.
    if (proc.getPattern() == index && proc.isPatternRunning())
        proc.setPatternRunning (false);
    else
    {
        proc.setPattern (index);
        proc.setPatternRunning (true);
    }
    refresh();
    if (onChanged) onChanged();
}

void PatternPanel::updateSources()
{
    proc.refreshPatternSources();
    const auto src = proc.getPatternSources();
    if (src.empty())
        sourceText = "No pads to play. Chop a track or select pads.";
    else
    {
        juce::String names;
        for (size_t i = 0; i < src.size() && i < 8; ++i)
            names << (i > 0 ? " " : "") << padLabel (src[i]);
        if (src.size() > 8)
            names << " +" << juce::String ((int) src.size() - 8);
        sourceText = juce::String ((int) src.size()) + (src.size() == 1 ? " pad: " : " pads: ") + names;
    }
}

void PatternPanel::refresh()
{
    updateSources();
    const bool running = proc.isPatternRunning();
    runBtn.setToggleState (running, juce::dontSendNotification);
    runBtn.setButtonText (running ? "STOP" : "START");
    rate.setSelectedId (proc.getPatternRate() + 1, juce::dontSendNotification);
    gate.setValue (proc.getPatternGate() * 100.0, juce::dontSendNotification);
    for (auto& t : tiles)
        t->repaint();
    chip->repaint();
    repaint();
}

void PatternPanel::tick()
{
    const int step = proc.isPatternRunning() ? proc.getPatternStep() : -1;
    if (step != lastStep)
    {
        lastStep = step;
        repaint (stepArea);
    }
}

void PatternPanel::resized()
{
    auto r = getLocalBounds().reduced (12, 8);
    auto side = r.removeFromRight (sideWidth (r.getWidth()));
    r.removeFromRight (panelGap + 4);

    // Tiles: a grid that takes all the room it is given.
    auto titleRow = r.removeFromTop (18);
    sourceArea = titleRow;
    stepArea = r.removeFromBottom (stepStripHeight);
    r.removeFromBottom (4);
    r.removeFromTop (4);
    const int rows = ((int) tiles.size() + tileCols - 1) / tileCols;
    for (int i = 0; i < (int) tiles.size(); ++i)
    {
        const int col = i % tileCols, row = i / tileCols;
        const int x0 = r.getWidth() * col / tileCols, x1 = r.getWidth() * (col + 1) / tileCols;
        const int y0 = r.getHeight() * row / rows, y1 = r.getHeight() * (row + 1) / rows;
        tiles[(size_t) i]->setBounds (r.getX() + x0, r.getY() + y0, x1 - x0, y1 - y0);
    }

    // Side column: transport button, rate and gate, then the drag chip filling what is left.
    runBtn.setBounds (side.removeFromTop (juce::jlimit (36, 52, side.getHeight() / 5)));
    side.removeFromTop (panelGap + 2);
    auto rateRow = side.removeFromTop (28);
    rateLabel.setBounds (rateRow.removeFromLeft (46));
    rate.setBounds (rateRow);
    side.removeFromTop (panelGap);
    auto gateRow = side.removeFromTop (28);
    gateLabel.setBounds (gateRow.removeFromLeft (46));
    gate.setBounds (gateRow);
    side.removeFromTop (panelGap + 2);
    chip->setBounds (side);
}

void PatternPanel::paint (juce::Graphics& g)
{
    g.setColour (dim);
    g.setFont (font (11.0f, true));
    auto title = sourceArea;
    g.drawText ("PATTERNS", title.removeFromLeft (80), juce::Justification::centredLeft, false);
    g.setColour (proc.getPatternSources().empty() ? warn : textMid);
    g.setFont (font (11.5f));
    g.drawText (sourceText, title, juce::Justification::centredLeft, true);

    // Step indicator: where in the one-bar loop the pattern is.
    const auto& pat = builtInPatterns()[(size_t) juce::jlimit (0, (int) builtInPatterns().size() - 1, proc.getPattern())];
    const int active = proc.isPatternRunning() ? proc.getPatternStep() : -1;
    const float w = (float) stepArea.getWidth() / (float) pat.steps;
    for (int s = 0; s < pat.steps; ++s)
    {
        auto cell = juce::Rectangle<float> ((float) stepArea.getX() + (float) s * w, (float) stepArea.getY(), w, (float) stepArea.getHeight())
                        .reduced (1.5f, 3.0f);
        g.setColour (s == active ? proc.theme.accent() : proc.theme.border().withAlpha (s % 4 == 0 ? 0.9f : 0.5f));
        g.fillRoundedRectangle (cell, 1.5f);
    }
}
} // namespace ui
