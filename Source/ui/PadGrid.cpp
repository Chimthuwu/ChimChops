#include "PadGrid.h"

using namespace chop;

namespace ui
{
namespace
{
const char* const padKeys = "awsedftgyhujkol;";
constexpr int bankRowHeight = 24;
} // namespace

void PadCell::drawThumbnail (juce::Graphics& g, juce::Rectangle<float> area, int pad) const
{
    const auto* s = proc.getSample();
    if (s == nullptr)
        return;
    const auto& ov = s->overview;
    const int n = (int) ov.mx.size();
    if (n <= 1)
        return;

    const auto p = proc.getPad (pad);
    const double len = juce::jmax (1e-9, s->lengthSec());
    const double end = proc.padEnd (pad);
    const double from = juce::jlimit (0.0, len, p.cue);
    const double to = juce::jlimit (from, len, end);
    const int a = juce::jlimit (0, n - 1, (int) (from / len * n));
    const int e = juce::jlimit (a + 1, n, (int) (to / len * n));
    const int steps = juce::jlimit (8, 56, area.getWidth() > 0 ? (int) area.getWidth() / 2 : 8);

    // The slice is scaled to its own peak, so quiet material still reads as a waveform instead of a
    // flat line and every pad thumbnail is legible without lying about relative level.
    std::vector<float> peaks ((size_t) steps, 0.0f);
    float loudest = 0.0f;
    for (int k = 0; k < steps; ++k)
    {
        const int b0 = a + (e - a) * k / steps;
        const int b1 = juce::jmax (b0 + 1, a + (e - a) * (k + 1) / steps);
        for (int b = b0; b < b1 && b < n; ++b)
            peaks[(size_t) k] = juce::jmax (peaks[(size_t) k], juce::jmax (std::abs (ov.mn[(size_t) b]),
                                                                        std::abs (ov.mx[(size_t) b])));
        loudest = juce::jmax (loudest, peaks[(size_t) k]);
    }
    const float scale = loudest > 1.0e-4f ? 1.0f / loudest : 0.0f;

    juce::Path shape;
    const float mid = area.getCentreY();
    const float amp = area.getHeight() * 0.46f;
    shape.startNewSubPath (area.getX(), mid);
    for (int k = 0; k < steps; ++k)
    {
        const float x = area.getX() + area.getWidth() * (float) k / (float) (steps - 1);
        shape.lineTo (x, mid - juce::jlimit (0.0f, 1.0f, peaks[(size_t) k] * scale) * amp);
    }
    shape.lineTo (area.getRight(), mid);

    juce::Path filled (shape);
    filled.lineTo (area.getRight(), mid);
    filled.lineTo (area.getX(), mid);
    filled.closeSubPath();

    // The thumbnail keeps the pad's identity but borrows the waveform gradient, so the grid and the
    // main view read as the same instrument.
    const auto tint = proc.theme.padColour (pad);
    juce::ColourGradient grad (tint.withAlpha (0.30f), area.getX(), area.getCentreY(),
                               proc.theme.waveformAt (0.72f).withAlpha (0.18f), area.getRight(), area.getCentreY(),
                               false);
    g.setGradientFill (grad);
    g.fillPath (filled);
    g.setColour (tint.withAlpha (0.85f));
    g.strokePath (shape, juce::PathStrokeType (1.0f));
}

void PadCell::paint (juce::Graphics& g)
{
    const int i = index();
    const auto p = proc.getPad (i);
    const auto b = getLocalBounds().toFloat().reduced (2.0f);
    const bool primary = proc.selectedPad == i;
    const bool selected = proc.isSelected (i) || primary;
    const bool hovered = isMouseOver (true);
    const auto tint = proc.theme.padColour (i);

    // Selected pads get a restrained neon halo, not a glowing card.
    if (primary && proc.theme.glow() > 0.01f)
    {
        g.setColour (proc.theme.accent().withAlpha (0.09f * proc.theme.glow()));
        g.fillRoundedRectangle (b.expanded (1.5f), 7.0f);
    }

    juce::Colour fill = p.hasCue() ? surfaceRaised : surface;
    if (hovered)
        fill = fill.brighter (0.05f);
    g.setColour (fill);
    g.fillRoundedRectangle (b, 6.0f);

    if (p.hasCue())
    {
        // A restrained identity strip, not a saturated gradient.
        g.setColour (tint.withAlpha (primary ? 0.85f : 0.45f));
        g.fillRoundedRectangle (b.withHeight (2.5f).reduced (1.0f, 0.0f), 1.2f);
    }

    if (dropHover == i)
    {
        g.setColour (proc.theme.accent().withAlpha (0.18f));
        g.fillRoundedRectangle (b, 6.0f);
    }

    // Live activity: a soft inner lift and a level bar along the bottom.
    if (level > 0.01f)
    {
        g.setColour (proc.theme.accent().withAlpha (0.10f * level));
        g.fillRoundedRectangle (b, 6.0f);
        g.setColour (proc.theme.accent().withAlpha (0.55f * level));
        g.fillRoundedRectangle (b.withTop (b.getBottom() - 2.0f).reduced (2.0f, 0.0f), 1.0f);
    }

    g.setColour (selected ? proc.theme.accent()
                          : (p.hasCue() ? proc.theme.border().brighter (0.30f) : proc.theme.border()));
    g.drawRoundedRectangle (b.reduced (0.5f), 6.0f, primary ? 2.0f : (selected ? 1.5f : 1.0f));

    if (primary)
    {
        // A corner marker so selection survives a monochrome display.
        juce::Path corner;
        const float m = 9.0f;
        corner.addTriangle (b.getX() + 1.0f, b.getY() + 1.0f, b.getX() + 1.0f + m, b.getY() + 1.0f,
                            b.getX() + 1.0f, b.getY() + 1.0f + m);
        g.setColour (proc.theme.accent());
        g.fillPath (corner);
    }

    auto inner = b.reduced (8.0f, 5.0f);
    auto top = inner.removeFromTop (19.0f);
    g.setColour (p.hasCue() ? text : dim);
    g.setFont (font (13.5f, true));
    g.drawText (padLabel (i), top.removeFromLeft (32.0f), juce::Justification::topLeft, false);

    // Keyboard key and MIDI note stack in the corner: both readable, neither competing with the
    // pad's identity.
    auto corner = top.removeFromRight (juce::jmax (18.0f, top.getWidth()));
    const juce::String keyName = juce::String::charToString ((juce::juce_wchar) padKeys[i % kPadsPerBank]).toUpperCase();
    g.setFont (font (8.5f, true));
    g.setColour (p.hasCue() ? textMid : dim.withAlpha (0.75f));
    g.drawText (keyName, corner.removeFromTop (10.0f), juce::Justification::topRight, false);
    g.setFont (font (8.0f));
    g.setColour (dim);
    g.drawText (proc.getPadNote (i) >= 0 ? noteName (proc.getPadNote (i)) : juce::String ("--"),
                corner.removeFromTop (9.0f), juce::Justification::topRight, false);

    if (! p.hasCue())
    {
        g.setColour (dim.withAlpha (0.7f));
        g.setFont (font (10.0f));
        g.drawText ("empty", inner, juce::Justification::bottomLeft, false);
        return;
    }

    auto thumb = inner.removeFromTop (juce::jmax (12.0f, inner.getHeight() * 0.58f)).reduced (0.0f, 1.0f);
    drawThumbnail (g, thumb, i);
    inner.removeFromTop (2.0f);

    const double length = proc.padEnd (i) - p.cue;
    auto bottom = inner.removeFromBottom (13.0f);
    if (p.favorite)
    {
        g.setColour (warn);
        g.setFont (font (9.0f, true));
        g.drawText (juce::String::fromUTF8 ("\xe2\x98\x85"), bottom.removeFromLeft (11.0f),
                    juce::Justification::bottomLeft, false);
    }
    g.setColour (text);
    g.setFont (monoFont (10.0f, true));
    g.drawText (juce::String (length, 2) + "s", bottom, juce::Justification::bottomLeft, false);

    juce::String badges;
    if (p.mode == PadMode::Gate) badges << "G ";
    if (p.mode == PadMode::Loop) badges << "L ";
    if (p.reverse) badges << "REV ";
    if (p.stemMask != 0xffffffffu && proc.numStems() > 0) badges << "STEM ";
    if (badges.isNotEmpty())
    {
        g.setColour (p.mode == PadMode::Trigger && ! p.reverse ? dim : proc.theme.accent().withAlpha (0.75f));
        g.setFont (font (8.5f, true));
        g.drawText (badges.trim(), inner, juce::Justification::bottomRight, false);
    }
}

void PadCell::mouseDown (const juce::MouseEvent& e)
{
    const int i = index();
    dragging = false;
    dropHover = -1;
    if (e.mods.isPopupMenu())
    {
        if (! proc.isSelected (i))
            proc.select (i, false);
        if (onSelect) onSelect();
        juce::PopupMenu m;
        const auto sel = proc.getSelection();
        const juce::String what = sel.size() > 1 ? juce::String ((int) sel.size()) + " pads" : padLabel (i);
        m.addItem (1, "Delete " + what);
        m.addItem (2, proc.getPad (i).favorite ? "Remove favorite" : "Make favorite");
        m.addItem (3, "Copy " + what + " to the next free pads");
        m.addItem (4, "Spread " + padLabel (i) + " across the bank in key (-7..+8)", proc.getPad (i).hasCue());
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this), [this, i, sel] (int r) {
            if (r == 1) proc.deletePads (sel);
            if (r == 2)
                for (int k : sel) { auto p = proc.getPad (k); p.favorite = ! proc.getPad (i).favorite; proc.setPad (k, p); }
            if (r == 3)
            {
                const int to = proc.firstEmptyPad (proc.bank);
                if (to >= 0) proc.movePads (sel, to, true);
            }
            if (r == 4) proc.keyShiftPad (i, proc.bank * kPadsPerBank);
            if (onSelect) onSelect();
        });
        return;
    }
    if (e.mods.isShiftDown() || e.mods.isCommandDown())
    {
        proc.select (i, true);
        if (onSelect) onSelect();
        return;
    }
    keepSelection = proc.isSelected (i) && proc.getSelection().size() > 1;
    if (! keepSelection)
        proc.select (i, false);
    if (onSelect) onSelect();

    if (! proc.getPad (i).hasCue())
    {
        proc.setCueAtPlayhead (i);
        if (onSelect) onSelect();
        return;
    }
    const bool keys = proc.apvts.getRawParameterValue ("keys")->load() > 0.5f;
    playingNote = keys ? kKeysRootNote : proc.getPadNote (i);
    proc.triggerFromUI (playingNote, true);
}

void PadCell::mouseDrag (const juce::MouseEvent& e)
{
    if (dragging || e.mods.isPopupMenu() || ! proc.getPad (index()).hasCue() || e.getDistanceFromDragStart() < 5)
        return;
    if (playingNote >= 0)
    {
        proc.triggerFromUI (playingNote, false);
        playingNote = -1;
    }
    const int over = padAtScreen ? padAtScreen (e.getScreenPosition()) : -1;
    if (over < 0)
    {
        dragging = true;
        dropHover = -1;
        if (onDragOut) onDragOut (e);
        return;
    }
    if (over != dropHover)
    {
        dropHover = over;
        repaint();
        if (auto* parent = getParentComponent())
            parent->repaint();
    }
}

void PadCell::mouseUp (const juce::MouseEvent& e)
{
    if (playingNote >= 0)
        proc.triggerFromUI (playingNote, false);
    playingNote = -1;
    const int i = index();
    if (! dragging && dropHover >= 0 && dropHover != i && onDropOnPad)
        onDropOnPad (dropHover, e.mods.isAltDown());
    else if (! dragging && keepSelection && e.getDistanceFromDragStart() < 5)
        proc.select (i, false);
    keepSelection = false;
    dropHover = -1;
    dragging = false;
    if (onSelect) onSelect();
}

//==============================================================================
PadGrid::PadGrid (FlayrChopProcessor& p) : proc (p)
{
    for (int b = 0; b < kNumBanks; ++b)
    {
        auto& btn = bankBtns[(size_t) b];
        btn.setButtonText (juce::String::charToString ((juce::juce_wchar) ('A' + b)));
        btn.setRadioGroupId (201);
        btn.setClickingTogglesState (true);
        btn.onClick = [this, b] {
            if (bankBtns[(size_t) b].getToggleState())
            {
                proc.bank = b;
                if (onChanged) onChanged();
            }
        };
        addAndMakeVisible (btn);
    }
    for (int i = 0; i < kPadsPerBank; ++i)
    {
        auto cell = std::make_unique<PadCell> (proc, i);
        cell->onSelect = [this] { if (onChanged) onChanged(); };
        cell->padAtScreen = [this] (juce::Point<int> screen) {
            const auto local = getLocalPoint (nullptr, screen);
            for (auto& c : cells)
                if (c->getBounds().contains (local))
                    return c->index();
            return -1;
        };
        cell->onDropOnPad = [this, raw = cell.get()] (int to, bool copy) {
            const int from = raw->index();
            auto sel = proc.getSelection();
            if (std::find (sel.begin(), sel.end(), from) == sel.end())
                sel = { from };
            proc.movePads (sel, to - (from - sel.front()), copy);
            if (onChanged) onChanged();
        };
        cell->onDragOut = [this] (const juce::MouseEvent& e) { if (onDragOut) onDragOut (e); };
        addAndMakeVisible (*cell);
        cells.push_back (std::move (cell));
    }
}

void PadGrid::paint (juce::Graphics& g)
{
    g.setColour (dim);
    g.setFont (font (textCaption, true));
    g.drawText ("PADS", 0, 0, 44, bankRowHeight, juce::Justification::centredLeft, false);

    // A compact count of the pads in use in the current bank.
    int used = 0;
    for (int i = proc.bank * kPadsPerBank; i < (proc.bank + 1) * kPadsPerBank; ++i)
        used += proc.getPad (i).hasCue() ? 1 : 0;
    g.setColour (dim.withAlpha (0.75f));
    g.setFont (font (9.5f, false));
    g.drawText (juce::String (used) + " / " + juce::String (kPadsPerBank), 0, 0, getWidth(), bankRowHeight,
                juce::Justification::centredRight, false);
}

void PadGrid::resized()
{
    auto r = getLocalBounds();
    auto banks = r.removeFromTop (bankRowHeight);
    banks.removeFromLeft (48);
    for (auto& b : bankBtns)
        b.setBounds (banks.removeFromLeft (34).reduced (2, 1));

    r.removeFromTop (2);
    const int cellW = r.getWidth() / 4, cellH = r.getHeight() / 4;
    for (int i = 0; i < kPadsPerBank; ++i)
    {
        const int col = i % 4, row = 3 - i / 4; // bottom row is pad 1, like an MPC
        cells[(size_t) i]->setBounds (r.getX() + col * cellW, r.getY() + row * cellH, cellW, cellH);
    }
}

void PadGrid::refresh()
{
    for (int b = 0; b < kNumBanks; ++b)
        bankBtns[(size_t) b].setToggleState (b == proc.bank, juce::dontSendNotification);
    for (auto& c : cells)
        c->repaint();
    repaint();
}

void PadGrid::updateLevels (const std::array<float, kNumPads>& targets)
{
    for (auto& c : cells)
    {
        const int i = c->index();
        const float target = targets[(size_t) i];
        const float next = target > levels[(size_t) i] ? target : levels[(size_t) i] * 0.82f;
        if (std::abs (next - levels[(size_t) i]) > 0.005f)
        {
            levels[(size_t) i] = next;
            c->level = next;
            c->repaint();
        }
    }
}
} // namespace ui
