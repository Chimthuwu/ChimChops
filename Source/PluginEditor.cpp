#include "PluginEditor.h"

using namespace chop;

namespace
{
// Drops can carry several items (some hosts add companion files); the first audio file wins. Text
// drags come from anywhere (a web page, a chat), and the check runs while the drag only hovers, so
// their paths get the same guard as project paths before anything is checked on disk: a hovering
// \\host\share\a.wav must not make Windows connect (and send the user's credentials) to host.
juce::File firstAudioFile (const juce::StringArray& items, bool fromText)
{
    for (auto item : items)
    {
        item = item.trim().unquoted();
        if (item.startsWithIgnoreCase ("file://"))
        {
            if (fromText && ! item.startsWithIgnoreCase ("file:///"))
                continue; // file://host/... names another machine
            item = juce::URL (item).getLocalFile().getFullPathName();
        }
        if (! juce::File::isAbsolutePath (item) || (fromText && ! chop::isSafeProjectPath (item)))
            continue;
        const juce::File f (item);
        if (chop::isAudioFile (f) && f.existsAsFile())
            return f;
    }
    return {};
}
} // namespace

//==============================================================================
FlayrChopEditor::FlayrChopEditor (FlayrChopProcessor& owner) : AudioProcessorEditor (owner), proc (owner)
{
    setLookAndFeel (&lnf);

    addAndMakeVisible (transport);
    transport.onLoad = [this] { choosFile(); };
    transport.onExport = [this] { showExportMenu(); };
    transport.onKit = [this] { showKitMenu(); };
    transport.onPlayToggle = [this] { togglePlay(); };
    transport.onCancel = [this] { proc.cancelWork(); };

    addAndMakeVisible (analysis);
    analysis.onChanged = [this] { refreshAll(); };

    addAndMakeVisible (wave);
    addAndMakeVisible (overview);
    wave.onViewChanged = [this] { overview.invalidateBase(); };
    wave.onSelectionChanged = [this] { refreshAll(); };

    addAndMakeVisible (stems);
    addAndMakeVisible (pads);
    pads.onChanged = [this] { refreshAll(); };
    pads.onDragOut = [this] (const juce::MouseEvent& e) { exportDrag (e); };

    addAndMakeVisible (inspector);
    inspector.onChanged = [this] { refreshAll(); };

    addAndMakeVisible (global);
    global.onChanged = [this] { refreshAll(); resized(); };
    global.onRunChop = [this] { runChop(); };

    // Waveform editing tools.
    for (auto* b : { &zoomOutBtn, &zoomInBtn, &nudgeLeftBtn, &nudgeRightBtn, &selectAllBtn,
                     &deleteBtn, &clearAllBtn, &snapBtn, &globalBtn })
        addAndMakeVisible (*b);

    zoomInBtn.setTooltip ("Zoom in around the playhead");
    zoomOutBtn.setTooltip ("Zoom out around the playhead");
    zoomInBtn.onClick = [this] { wave.zoomAround (proc.getPlayhead(), 0.5); };
    zoomOutBtn.onClick = [this] { wave.zoomAround (proc.getPlayhead(), 2.0); };
    nudgeLeftBtn.setTooltip ("Nudge selected cues earlier (shift: a 16th note; arrow keys work too)");
    nudgeRightBtn.setTooltip ("Nudge selected cues later (shift: a 16th note; arrow keys work too)");
    nudgeLeftBtn.onClick = [this] { nudgeSelection (-1, juce::ModifierKeys::currentModifiers.isShiftDown()); };
    nudgeRightBtn.onClick = [this] { nudgeSelection (1, juce::ModifierKeys::currentModifiers.isShiftDown()); };
    nudgeLeftBtn.setRepeatSpeed (350, 60);
    nudgeRightBtn.setRepeatSpeed (350, 60);
    selectAllBtn.setTooltip ("Select every pad in this bank (shift-click pads to pick several)");
    selectAllBtn.onClick = [this] { proc.selectAll (proc.bank); refreshAll(); };
    deleteBtn.setTooltip ("Delete the selected cues (backspace)");
    deleteBtn.getProperties().set ("danger", true);
    deleteBtn.onClick = [this] { deleteSelection(); };
    clearAllBtn.setTooltip ("Clear every pad");
    clearAllBtn.onClick = [this] {
        juce::PopupMenu m;
        m.addItem (1, "Clear this bank");
        m.addItem (2, "Clear all 4 banks");
        m.addItem (3, "Clear all, except favourites");
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (clearAllBtn), [this] (int r) {
            std::vector<int> which;
            for (int i = 0; i < kNumPads; ++i)
                if ((r == 1 && i / kPadsPerBank == proc.bank) || r == 2 || (r == 3 && ! proc.getPad (i).favorite))
                    which.push_back (i);
            if (r > 0)
                proc.deletePads (which);
            refreshAll();
        });
    };
    addAndMakeVisible (mixViewBtn);
    addAndMakeVisible (stemsViewBtn);
    mixViewBtn.onClick = [this] { wave.setStemView (false); refreshAll(); };
    mixViewBtn.setTooltip ("The whole track, one colourful waveform");
    stemsViewBtn.onClick = [this] { wave.setStemView (true); refreshAll(); };
    stemsViewBtn.setTooltip ("One lane per separated stem, from its own audio");

    snapBtn.setClickingTogglesState (true);
    snapBtn.setTooltip ("Moved cues snap to the nearest transient");
    snapBtn.onClick = [this] { proc.snapUI = snapBtn.getToggleState(); };
    globalBtn.setClickingTogglesState (true);
    globalBtn.setTooltip ("Show global playback, quantise and auto-chop settings");
    globalBtn.onClick = [this] {
        showGlobal = globalBtn.getToggleState();
        resized();
        repaint();
    };

    stems.onHeightChanged = [this] { resized(); repaint(); };

    addChildComponent (appearance);
    appearance.onChanged = [this] { applyTheme(); };
    appearance.onDismissed = [this] { appearanceOpen = false; };
    transport.onAppearance = [this] { setAppearanceOpen (! appearanceOpen); };

    lnf.setTheme (proc.theme);

    proc.addChangeListener (this);
    setResizable (true, true);
    setResizeLimits (1000, 700, 2000, 1400);
    setWantsKeyboardFocus (true); // pads on the computer keyboard, space to play, arrows to nudge
    setSize (1180, 780);
    refreshAll();
    wave.resetView();
    startTimerHz (30);
}

FlayrChopEditor::~FlayrChopEditor()
{
    proc.removeChangeListener (this);
    setLookAndFeel (nullptr);
}

//==============================================================================
void FlayrChopEditor::refreshAll()
{
    transport.refresh();
    analysis.refresh();
    stems.refresh();
    pads.refresh();
    inspector.refresh();
    global.refresh();

    if (proc.hasSample())
    {
        if (wave.viewLen <= 0.0)
            wave.resetView();
    }
    else
    {
        wave.viewLen = 0.0;
    }

    if (proc.theme.version() != lastThemeVersion)
        applyTheme();
    else
        appearance.refreshFromTheme();

    // STEMS is only meaningful once the track really has separated stems; otherwise fall back to MIX.
    const bool canShowStems = proc.numStems() > 0;
    if (! canShowStems && wave.isStemView())
        wave.setStemView (false);
    stemsViewBtn.setEnabled (canShowStems);
    mixViewBtn.setToggleState (! wave.isStemView(), juce::dontSendNotification);
    stemsViewBtn.setToggleState (wave.isStemView(), juce::dontSendNotification);

    snapBtn.setToggleState (proc.snapUI, juce::dontSendNotification);
    globalBtn.setToggleState (showGlobal, juce::dontSendNotification);
    wave.invalidateBase();
    overview.invalidateBase();
    repaint();
}

void FlayrChopEditor::applyTheme()
{
    lastThemeVersion = proc.theme.version();
    lnf.setTheme (proc.theme);
    sendLookAndFeelChange();
    appearance.refreshFromTheme();
    stems.refresh(); // fader and channel colours come from the theme
    wave.invalidateBase();
    overview.invalidateBase();
    for (auto* c : getChildren())
        c->repaint();
    repaint();
}

void FlayrChopEditor::setAppearanceOpen (bool shouldBeOpen)
{
    appearanceOpen = shouldBeOpen;
    appearance.setPanelVisible (appearanceOpen);
    if (appearanceOpen)
        appearance.toFront (false);
    resized();
}

void FlayrChopEditor::timerCallback()
{
    // Pad glow follows the voices.
    std::array<float, kNumPads> levels {};
    std::vector<std::pair<int, double>> voices;
    voices.reserve (proc.sampler.views.size());
    for (const auto& v : proc.sampler.views)
    {
        const int p = v.pad.load();
        voices.push_back ({ p, v.sourceSec.load() });
        if (p >= 0)
            levels[(size_t) p] = juce::jmax (levels[(size_t) p], v.level.load());
    }
    pads.updateLevels (levels);

    // Only the moving columns of the waveform and overview are repainted.
    const double playhead = proc.hasSample() ? proc.getPlayhead() : -1.0;
    wave.updateTransport (playhead, voices);
    overview.updateTransport (playhead, voices);
    if (proc.hasSample())
    {
        transport.updatePosition (playhead, proc.getSample()->lengthSec());

        // While the music is playing and the waveform is zoomed in, page the view along with the
        // playhead. Static content changes only when a page turn actually happens.
        const auto* sample = proc.getSample();
        const bool moving = proc.isPlaying() || proc.sampler.followVoice.load() >= 0;
        if (moving && wave.viewLen < sample->lengthSec() - 1e-6
            && (playhead > wave.viewStart + wave.viewLen * 0.92 || playhead < wave.viewStart))
        {
            wave.viewStart = playhead - wave.viewLen * 0.08;
            wave.clampView();
            wave.invalidateBase();
            overview.invalidateBase();
        }
    }

    transport.refresh();
    analysis.updateDynamic();

    // Structural changes (a load finishing, stems arriving, background work starting) do a full
    // refresh; ordinary playback ticks do not.
    if (proc.getSample() != lastSample || proc.numStems() != lastStemCount || proc.getBusy() != lastBusy)
    {
        const bool sampleChanged = proc.getSample() != lastSample;
        lastSample = proc.getSample();
        lastStemCount = proc.numStems();
        lastBusy = proc.getBusy();
        if (sampleChanged)
            wave.viewLen = 0.0;
        refreshAll();
    }
}

//==============================================================================
void FlayrChopEditor::paint (juce::Graphics& g)
{
    g.setGradientFill (juce::ColourGradient (ui::bg, 0.0f, 0.0f, ui::bgDeep, 0.0f, (float) getHeight(), false));
    g.fillAll();

    if (! toolbarArea.isEmpty())
    {
        g.setColour (ui::dim);
        g.setFont (ui::font (ui::textCaption, true));
        g.drawText ("EDIT", toolbarArea.getX(), toolbarArea.getY(), 34, toolbarArea.getHeight(),
                    juce::Justification::centredLeft, false);
        g.setColour (ui::lineSoft);
        g.drawHorizontalLine (toolbarArea.getY() - 1, (float) toolbarArea.getX(),
                              (float) toolbarArea.getRight());
    }
}

void FlayrChopEditor::paintOverChildren (juce::Graphics& g)
{
    if (! fileHover)
        return;
    g.setColour (proc.theme.accent().withAlpha (0.10f));
    g.fillRect (getLocalBounds());
    g.setColour (proc.theme.accent());
    g.drawRect (getLocalBounds(), 2);
    g.setFont (ui::font (21.0f, true));
    g.setColour (ui::text);
    g.drawText ("Drop to load", getLocalBounds(), juce::Justification::centred);
}

void FlayrChopEditor::setCompactLayout (bool shouldBeCompact)
{
    if (compact == shouldBeCompact)
        return;
    compact = shouldBeCompact;
    transport.setCompact (compact);
    inspector.setAdvancedOpen (! compact);
    showGlobal = ! compact;
    globalBtn.setToggleState (showGlobal, juce::dontSendNotification);
}

void FlayrChopEditor::resized()
{
    setCompactLayout (getWidth() < 1120 || getHeight() < 720);

    auto r = getLocalBounds().reduced (12);

    transport.setBounds (r.removeFromTop (compact ? 42 : 50));
    r.removeFromTop (compact ? 6 : 8);

    analysis.setBounds (r.removeFromTop (compact ? 52 : 60));
    r.removeFromTop (compact ? 6 : 8);

    toolbarArea = r.removeFromTop (compact ? 24 : 26);
    r.removeFromTop (compact ? 4 : 6);

    auto t = toolbarArea;
    t.removeFromLeft (38); // "EDIT" caption, painted by the editor
    zoomOutBtn.setBounds (t.removeFromLeft (24).reduced (0, 1));
    zoomInBtn.setBounds (t.removeFromLeft (24).reduced (0, 1));
    t.removeFromLeft (8);
    nudgeLeftBtn.setBounds (t.removeFromLeft (26).reduced (0, 1));
    nudgeRightBtn.setBounds (t.removeFromLeft (26).reduced (0, 1));
    t.removeFromLeft (10);
    selectAllBtn.setBounds (t.removeFromLeft (82).reduced (0, 1));
    deleteBtn.setBounds (t.removeFromLeft (62).reduced (0, 1));
    clearAllBtn.setBounds (t.removeFromLeft (78).reduced (0, 1));

    globalBtn.setBounds (t.removeFromRight (66).reduced (0, 1));
    t.removeFromRight (4);
    snapBtn.setBounds (t.removeFromRight (54).reduced (0, 1));
    t.removeFromRight (8);
    stemsViewBtn.setBounds (t.removeFromRight (54).reduced (0, 1));
    mixViewBtn.setBounds (t.removeFromRight (40).reduced (0, 1));

    const int footerH = juce::jlimit (compact ? 250 : 300, compact ? 300 : 400,
                                      (int) (r.getHeight() * 0.395f));
    auto footer = r.removeFromBottom (footerH);
    r.removeFromBottom (compact ? 4 : 6);

    // The stem strip stays reachable at every size: when there are no stems it is the separate
    // action, and when there are stems it is the mix. It is shallow in a compact window.
    // The channel rack asks for the height it needs (one row per stem, more when expanded); the
    // waveform always keeps a usable amount of the window.
    const int overviewH = compact ? 22 : 26;
    const int mixerH = juce::jlimit (compact ? 34 : 42,
                                     juce::jmax (compact ? 34 : 42, r.getHeight() - overviewH - 4 - 90),
                                     stems.preferredHeight (compact));
    stemsArea = r.removeFromBottom (mixerH);
    r.removeFromBottom (compact ? 4 : 6);
    stems.setVisible (true);
    stems.setBounds (stemsArea);

    overviewArea = r.removeFromBottom (overviewH);
    r.removeFromBottom (4);
    waveArea = r;
    wave.setBounds (waveArea);
    overview.setBounds (overviewArea);

    // Bottom: pads | contextual inspector | global / advanced.
    padsArea = footer.removeFromLeft (juce::jlimit (280, footer.getHeight(), 420));
    footer.removeFromLeft (10);
    pads.setBounds (padsArea);

    const bool globalFits = showGlobal;
    if (globalFits)
    {
        globalArea = compact ? footer : footer.removeFromRight (264);
        if (! compact)
            footer.removeFromRight (10);
        global.setVisible (true);
        global.setBounds (globalArea);

        if (compact)
        {
            // Compact: global settings replace the inspector instead of squeezing all three.
            inspector.setVisible (false);
            inspectorArea = {};
        }
        else
        {
            inspector.setVisible (true);
            inspectorArea = footer;
            inspector.setBounds (inspectorArea);
        }
    }
    else
    {
        global.setVisible (false);
        inspector.setVisible (true);
        inspectorArea = footer;
        inspector.setBounds (inspectorArea);
    }

    // The appearance popover floats under the cog, inside the window at every size.
    if (appearanceOpen)
    {
        const int w = juce::jmin (ui::AppearancePanel::preferredWidth, getWidth() - 24);
        const int h = ui::AppearancePanel::preferredHeight;
        const int x = juce::jlimit (12, juce::jmax (12, getWidth() - w - 12),
                                    transport.gearBounds().getRight() - w);
        appearance.setBounds (x, transport.getBottom() + 6, w, h);
        appearance.toFront (false);
    }
}

//==============================================================================
void FlayrChopEditor::togglePlay()
{
    if (! proc.hasSample())
        return;
    if (proc.isPlaying())
        proc.stop();
    else
        proc.play();
}

void FlayrChopEditor::nudgeSelection (int direction, bool big)
{
    // Small steps scale with the zoom (about 2 px); shift moves by a 16th note.
    const double small = juce::jmax (0.0005, wave.viewLen / juce::jmax (1, wave.getWidth()) * 2.0);
    const double step = big ? 15.0 / juce::jmax (20.0, proc.getSampleBpm()) : small;
    proc.nudge (proc.getSelection(), direction * step);
    refreshAll();
}

void FlayrChopEditor::deleteSelection()
{
    proc.deletePads (proc.getSelection());
    refreshAll();
}

juce::File FlayrChopEditor::slicesFolder()
{
    // A permanent folder: DAWs reference dropped files where they are, so never use a temp folder.
    return juce::File::getSpecialLocation (juce::File::userMusicDirectory).getChildFile ("ChimChops").getChildFile ("Slices");
}

void FlayrChopEditor::exportDrag (const juce::MouseEvent&)
{
    juce::StringArray files;
    for (int i : proc.getSelection())
        if (proc.getPad (i).hasCue())
        {
            const auto f = proc.exportSlice (i, slicesFolder());
            if (f.existsAsFile())
                files.add (f.getFullPathName());
        }
    if (! files.isEmpty())
        juce::DragAndDropContainer::performExternalDragDropOfFiles (files, false, this);
}

void FlayrChopEditor::runChop()
{
    const int m = proc.chopModeUI;
    const int first = proc.bank * kPadsPerBank;
    const int count = juce::jmin (proc.chopCountUI, kNumPads - first);
    if (m == 5)
        proc.slicerFromPlayhead (first, count, global.chopSpacingBeats() / 4.0);
    else if (m == 6)
        proc.randomCues (first, count);
    else if (m == 7)
        proc.keyShiftPad (proc.selectedPad, first);
    else
    {
        const auto mode = m == 0 ? analysis::ChopMode::Auto : m == 4 ? analysis::ChopMode::Even : analysis::ChopMode::Beats;
        const double beats = m == 2 ? 2.0 : m == 3 ? 4.0 : 1.0;
        proc.chop (mode, count, first, beats);
    }
    refreshAll();
}

bool FlayrChopEditor::keyPressed (const juce::KeyPress& k)
{
    if (k == juce::KeyPress::escapeKey && appearanceOpen)
    {
        setAppearanceOpen (false);
        return true;
    }
    if (k == juce::KeyPress::spaceKey)
    {
        togglePlay();
        return true;
    }
    if (k.getKeyCode() == juce::KeyPress::leftKey || k.getKeyCode() == juce::KeyPress::rightKey)
    {
        nudgeSelection (k.getKeyCode() == juce::KeyPress::leftKey ? -1 : 1, k.getModifiers().isShiftDown());
        return true;
    }
    if (k == juce::KeyPress::backspaceKey || k == juce::KeyPress::deleteKey)
    {
        deleteSelection();
        return true;
    }
    // Undo/redo: one step per gesture (a slider drag or a cue move is one step, not dozens).
    if (k.getModifiers().isCommandDown())
    {
        const auto c = juce::CharacterFunctions::toLowerCase (k.getTextCharacter());
        if (c == 'z')
        {
            if (k.getModifiers().isShiftDown()) proc.redo();
            else proc.undo();
            refreshAll();
            return true;
        }
        if (c == 'y')
        {
            proc.redo();
            refreshAll();
            return true;
        }
    }
    // Ctrl/Cmd+A: the SELECT ALL button's shortcut, so the inspector's multi-edit (pad mode, choke,
    // reverse and so on) can be applied to a whole bank without clicking each pad.
    if (k.getModifiers().isCommandDown()
        && juce::CharacterFunctions::toLowerCase (k.getTextCharacter()) == 'a')
    {
        proc.selectAll (proc.bank);
        refreshAll();
        return true;
    }
    // Pad keys are handled in keyStateChanged (they need key-up too).
    const auto c = juce::CharacterFunctions::toLowerCase (k.getTextCharacter());
    for (int i = 0; i < kPadsPerBank; ++i)
        if (c == (juce::juce_wchar) ui::padKeyChar (i) && ! k.getModifiers().isCommandDown())
            return true;
    return false;
}

bool FlayrChopEditor::keyStateChanged (bool)
{
    bool used = false;
    for (int i = 0; i < kPadsPerBank; ++i)
    {
        const bool down = juce::KeyPress::isKeyCurrentlyDown ((int) ui::padKeyChar (i))
                          || juce::KeyPress::isKeyCurrentlyDown ((int) juce::CharacterFunctions::toUpperCase ((juce::juce_wchar) ui::padKeyChar (i)));
        if (down == keyHeld[(size_t) i])
            continue;
        keyHeld[(size_t) i] = down;
        used = true;
        const int pad = proc.bank * kPadsPerBank + i;
        const bool keysMode = proc.apvts.getRawParameterValue ("keys")->load() > 0.5f;
        if (down)
        {
            if (! keysMode && ! proc.getPad (pad).hasCue())
            {
                proc.setCueAtPlayhead (pad); // empty pad: drop a cue at the playhead
                refreshAll();
                continue;
            }
            proc.select (pad, false);
            refreshAll();
        }
        proc.triggerFromUI (keysMode ? kKeysRootNote + i - 7 : proc.getPadNote (pad), down);
    }
    return used;
}

//==============================================================================
bool FlayrChopEditor::isInterestedInFileDrag (const juce::StringArray& files)
{
    return firstAudioFile (files, false) != juce::File();
}

void FlayrChopEditor::filesDropped (const juce::StringArray& files, int, int)
{
    fileHover = false;
    loadDropped (firstAudioFile (files, false));
    repaint();
}

bool FlayrChopEditor::isInterestedInTextDrag (const juce::String& text)
{
    return firstAudioFile (juce::StringArray::fromLines (text), true) != juce::File();
}

void FlayrChopEditor::textDropped (const juce::String& text, int, int)
{
    fileHover = false;
    loadDropped (firstAudioFile (juce::StringArray::fromLines (text), true));
    repaint();
}

void FlayrChopEditor::loadDropped (const juce::File& f)
{
    if (! f.existsAsFile())
        return;
    wave.viewLen = 0.0;
    proc.loadFile (f);
}

void FlayrChopEditor::choosFile()
{
    chooser = std::make_unique<juce::FileChooser> ("Load a sample", juce::File(), chop::audioFileWildcards().joinIntoString (";"));
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                          [this] (const juce::FileChooser& fc) {
                              const auto f = fc.getResult();
                              if (f.existsAsFile())
                              {
                                  wave.viewLen = 0.0;
                                  proc.loadFile (f);
                              }
                          });
}

void FlayrChopEditor::showKitMenu()
{
    juce::PopupMenu m;
    m.addItem (1, "Save kit...", proc.hasSample());
    m.addItem (2, "Load kit...");
    m.addSeparator();
    m.addItem (3, "Reset MIDI notes to C1 upwards");
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&transport), [this] (int r) {
        if (r == 0)
            return;
        if (r == 3)
        {
            proc.resetPadNotes();
            refreshAll();
            return;
        }
        if (r == 1)
        {
            const auto suggested = juce::File::getSpecialLocation (juce::File::userMusicDirectory)
                                       .getChildFile (juce::File::createLegalFileName (proc.getFileName()) + ".flayrkit");
            chooser = std::make_unique<juce::FileChooser> ("Save a kit", suggested, "*.flayrkit");
            chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles
                                      | juce::FileBrowserComponent::warnAboutOverwriting,
                                  [this] (const juce::FileChooser& fc) {
                                      auto f = fc.getResult();
                                      if (f == juce::File())
                                          return;
                                      if (! f.hasFileExtension ("flayrkit"))
                                          f = f.withFileExtension ("flayrkit");
                                      juce::String error;
                                      if (! proc.saveKit (f, error))
                                          proc.setStatus (error);
                                      refreshAll();
                                  });
            return;
        }
        chooser = std::make_unique<juce::FileChooser> ("Load a kit",
                                                       juce::File::getSpecialLocation (juce::File::userMusicDirectory), "*.flayrkit");
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                              [this] (const juce::FileChooser& fc) {
                                  const auto f = fc.getResult();
                                  if (f == juce::File())
                                      return;
                                  juce::String error;
                                  if (! proc.loadKit (f, error))
                                      proc.setStatus (error);
                                  refreshAll();
                              });
    });
}

void FlayrChopEditor::showExportMenu()
{
    juce::PopupMenu m;
    const bool ready = proc.currentRender() != nullptr;
    m.addItem (1, "Export track at current key and tempo...", ready);
    m.addItem (2, "Export track + stems...", ready && proc.numStems() > 0);
    m.addItem (3, "Export this bank's slices...", ready);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&transport), [this] (int r) {
        if (r == 0)
            return;
        chooser = std::make_unique<juce::FileChooser> ("Choose a folder", juce::File::getSpecialLocation (juce::File::userMusicDirectory));
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories,
                              [this, r] (const juce::FileChooser& fc) {
                                  const auto dir = fc.getResult();
                                  if (dir == juce::File())
                                      return;
                                  // The worker renders and writes in blocks; the UI stays live and
                                  // the Cancel button stops it between blocks and files.
                                  if (r == 1 || r == 2)
                                      proc.exportAll (dir, r == 2, true);
                                  else
                                      proc.exportBank (dir, proc.bank, true);
                              });
    });
}
