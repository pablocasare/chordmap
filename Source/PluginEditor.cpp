#include "PluginEditor.h"
#include <algorithm>

// =========================================================================
// MidiDragTile — proven Undertow performExternalDragDropOfFiles pattern
// =========================================================================
MidiDragTile::MidiDragTile (ChordMapProcessor& processor, const twui::Fonts& f, int trackIdx,
                            const juce::String& title, juce::Colour accent)
    : proc (processor), fonts (f), trackIndex (trackIdx), label (title), accentCol (accent)
{
    setMouseCursor (juce::MouseCursor::DraggingHandCursor);
}

void MidiDragTile::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced (0.5f);
    bool hov = isMouseOver();

    g.setColour (hov ? twui::col::cardHover : twui::col::card);
    g.fillRoundedRectangle (r, 7.0f);

    // Subtle dashed accent border for unmistakable drag-to-DAW affordance
    juce::Path border;
    border.addRoundedRectangle (r, 7.0f);
    juce::Path dashed;
    const float dashLen[] = { 4.0f, 3.0f };
    juce::PathStrokeType (1.0f).createDashedStroke (dashed, border, dashLen, 2);
    g.setColour (hov ? accentCol : accentCol.withAlpha (0.55f));
    g.fillPath (dashed);

    // 6-dot drag grip on the left
    g.setColour (twui::col::dim);
    float gx = r.getX() + 9.0f;
    float gy = r.getCentreY() - 6.0f;
    for (int row = 0; row < 3; ++row)
        for (int col = 0; col < 2; ++col)
            g.fillEllipse (gx + col * 4.5f, gy + row * 4.5f, 2.2f, 2.2f);

    // Track color indicator dot
    g.setColour (accentCol);
    g.fillEllipse (r.getX() + 24.0f, r.getCentreY() - 4.0f, 8.0f, 8.0f);

    // Track name + "Drag MIDI" sub-label
    g.setColour (twui::col::ink);
    g.setFont (fonts.bld (12.0f));
    g.drawText (label, (int) r.getX() + 38, (int) r.getY() + 6, getWidth() - 78, 16, juce::Justification::centredLeft, true);

    g.setColour (twui::col::sub);
    g.setFont (fonts.mon (9.0f));
    g.drawText ("DRAG .MID", (int) r.getX() + 38, (int) r.getY() + 22, getWidth() - 78, 13, juce::Justification::centredLeft, true);

    // Mini MIDI sparkline preview on right
    auto snap = proc.getModelSnapshot();
    const float px = r.getRight() - 38.0f, pw = 30.0f, py = r.getCentreY() - 8.0f;
    double totalB = std::max (4.0, snap.totalBeats());

    auto drawNotes = [&] (const std::vector<tw::MidiNote>& ns, juce::Colour c)
    {
        if (ns.empty()) return;
        int lo = 127, hi = 0;
        for (const auto& n : ns) { lo = std::min (lo, n.pitch); hi = std::max (hi, n.pitch); }
        g.setColour (c);
        for (const auto& n : ns)
        {
            float nx = px + (float) (n.startBeat / totalB) * pw;
            float nw = std::max (1.8f, (float) (n.lengthBeats / totalB) * pw);
            float ny = py + (hi > lo ? 14.0f * (float) (hi - n.pitch) / (float) (hi - lo) : 7.0f);
            g.fillRect (nx, ny, nw, 2.0f);
        }
    };

    if (trackIndex >= 0 && trackIndex < (int) snap.tracks.size())
    {
        drawNotes (snap.tracks[(size_t) trackIndex].notes, accentCol);
    }
    else
    {
        for (const auto& t : snap.tracks)
            drawNotes (t.notes, juce::Colour (t.colourARGB).withAlpha (0.8f));
    }
}

void MidiDragTile::mouseDrag (const juce::MouseEvent& e)
{
    if (dragging || e.getDistanceFromDragStart() < 6) return;
    dragging = true;
    auto dir = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("TokenWiseChordMap");
    dir.createDirectory();
    auto file = dir.getChildFile (proc.suggestedMidiFileName (trackIndex));
    if (proc.exportTrackMidi (trackIndex, file))
        juce::DragAndDropContainer::performExternalDragDropOfFiles ({ file.getFullPathName() }, false, this);
}

// =========================================================================
// TrackSidebar
// =========================================================================
TrackSidebar::TrackSidebar (ChordMapProcessor& processor, const twui::Fonts& f)
    : proc (processor), fonts (f)
{
    syncFromProcessor();
}

void TrackSidebar::syncFromProcessor()
{
    snap = proc.getModelSnapshot();
    repaint();
}

juce::Rectangle<int> TrackSidebar::cardRect (int index) const
{
    return { 10, 42 + index * 78, getWidth() - 20, 70 };
}

juce::Rectangle<int> TrackSidebar::soloRect (int index) const
{
    auto c = cardRect (index);
    return { c.getRight() - 56, c.getY() + 10, 22, 20 };
}

juce::Rectangle<int> TrackSidebar::muteRect (int index) const
{
    auto c = cardRect (index);
    return { c.getRight() - 30, c.getY() + 10, 22, 20 };
}

juce::Rectangle<int> TrackSidebar::volRect (int index) const
{
    auto c = cardRect (index);
    return { c.getX() + 14, c.getBottom() - 18, c.getWidth() - 24, 10 };
}

juce::Rectangle<int> TrackSidebar::addBtnRect() const
{
    return { 10, getHeight() - 44, getWidth() - 20, 32 };
}

juce::Rectangle<int> TrackSidebar::clearBtnRect() const
{
    return { getWidth() - 56, 10, 46, 22 };
}

juce::Rectangle<int> TrackSidebar::demoBtnRect() const
{
    return { getWidth() - 108, 10, 46, 22 };
}

void TrackSidebar::paint (juce::Graphics& g)
{
    g.fillAll (twui::col::panel);

    g.setColour (twui::col::border);
    g.drawVerticalLine (getWidth() - 1, 0.0f, (float) getHeight());

    // Header
    g.setColour (twui::col::sub);
    g.setFont (fonts.caps (10.0f));
    g.drawText ("TRACKS", 14, 10, 80, 22, juce::Justification::centredLeft);

    auto drawMiniBtn = [&] (juce::Rectangle<int> r, const juce::String& txt)
    {
        g.setColour (twui::col::card);
        g.fillRoundedRectangle (r.toFloat(), 4.0f);
        g.setColour (twui::col::border);
        g.drawRoundedRectangle (r.toFloat().reduced (0.5f), 4.0f, 1.0f);
        g.setColour (twui::col::sub);
        g.setFont (fonts.med (10.0f));
        g.drawText (txt, r, juce::Justification::centred);
    };
    drawMiniBtn (demoBtnRect(), "Demo");
    drawMiniBtn (clearBtnRect(), "Clear");

    // Track cards
    for (int i = 0; i < (int) snap.tracks.size(); ++i)
    {
        const auto& tr = snap.tracks[(size_t) i];
        auto c = cardRect (i).toFloat();
        if (c.getBottom() > (float) addBtnRect().getY() - 6.0f) break;

        bool active = (i == snap.activeTrackIndex);
        juce::Colour trCol (tr.colourARGB);

        g.setColour (active ? twui::col::cardHover : twui::col::card);
        g.fillRoundedRectangle (c, 8.0f);

        // Left color accent bar
        g.setColour (trCol);
        g.fillRoundedRectangle (c.getX(), c.getY() + 6.0f, 4.0f, c.getHeight() - 12.0f, 2.0f);

        g.setColour (active ? trCol.withAlpha (0.9f) : twui::col::border);
        g.drawRoundedRectangle (c.reduced (0.5f), 8.0f, active ? 1.5f : 1.0f);

        // Name & preset
        g.setColour (tr.muted ? twui::col::dim : twui::col::ink);
        g.setFont (fonts.bld (13.0f));
        g.drawText (tr.name, (int) c.getX() + 14, (int) c.getY() + 8, (int) c.getWidth() - 74, 18, juce::Justification::centredLeft, true);

        g.setColour (twui::col::sub);
        g.setFont (fonts.med (10.5f));
        g.drawText (tw::voicePresetName (tr.preset), (int) c.getX() + 14, (int) c.getY() + 26, (int) c.getWidth() - 74, 14, juce::Justification::centredLeft, true);

        // Solo & Mute pills
        auto sr = soloRect (i).toFloat();
        g.setColour (tr.solo ? twui::col::purple : twui::col::bgDeep);
        g.fillRoundedRectangle (sr, 4.0f);
        g.setColour (tr.solo ? twui::col::bgDeep : twui::col::sub);
        g.setFont (fonts.bld (10.0f));
        g.drawText ("S", sr, juce::Justification::centred);

        auto mr = muteRect (i).toFloat();
        g.setColour (tr.muted ? twui::col::amber : twui::col::bgDeep);
        g.fillRoundedRectangle (mr, 4.0f);
        g.setColour (tr.muted ? twui::col::bgDeep : twui::col::sub);
        g.setFont (fonts.bld (10.0f));
        g.drawText ("M", mr, juce::Justification::centred);

        // Sleek volume bar
        auto vr = volRect (i).toFloat();
        float cy = vr.getCentreY();
        auto vTrack = juce::Rectangle<float> (vr.getX(), cy - 2.0f, vr.getWidth(), 4.0f);
        g.setColour (twui::col::bgDeep);
        g.fillRoundedRectangle (vTrack, 2.0f);

        float fillW = std::clamp (tr.volume, 0.0f, 1.0f) * vr.getWidth();
        g.setColour (tr.muted ? twui::col::faint : trCol.withAlpha (0.85f));
        g.fillRoundedRectangle (vr.getX(), cy - 2.0f, fillW, 4.0f, 2.0f);
        g.setColour (twui::col::ink);
        g.fillEllipse (vr.getX() + fillW - 4.0f, cy - 4.0f, 8.0f, 8.0f);
    }

    // + Add Track button
    auto ab = addBtnRect().toFloat();
    g.setColour (twui::col::card);
    g.fillRoundedRectangle (ab, 7.0f);
    g.setColour (twui::col::borderHi);
    g.drawRoundedRectangle (ab.reduced (0.5f), 7.0f, 1.0f);
    g.setColour (twui::col::teal);
    g.setFont (fonts.bld (12.0f));
    g.drawText ("+ Add Track", ab, juce::Justification::centred);
}

void TrackSidebar::updateTrackVolumeFromX (int trackIdx, int mouseX)
{
    auto vr = volRect (trackIdx);
    float norm = std::clamp ((float) (mouseX - vr.getX()) / (float) std::max (1, vr.getWidth()), 0.0f, 1.0f);
    proc.modifyModel ([&] (tw::ProjectModel& m)
    {
        if (trackIdx >= 0 && trackIdx < (int) m.tracks.size())
            m.tracks[(size_t) trackIdx].volume = norm;
    });
    syncFromProcessor();
}

void TrackSidebar::mouseDown (const juce::MouseEvent& e)
{
    auto pt = e.getPosition();

    if (clearBtnRect().contains (pt))
    {
        if (onBeforeEdit) onBeforeEdit();
        proc.modifyModel ([] (tw::ProjectModel& m) { m.clearProject(); });
        syncFromProcessor();
        if (onTracksChanged) onTracksChanged();
        return;
    }

    if (demoBtnRect().contains (pt))
    {
        if (onBeforeEdit) onBeforeEdit();
        proc.modifyModel ([] (tw::ProjectModel& m) { m.loadDefaultStarter(); });
        syncFromProcessor();
        if (onTracksChanged) onTracksChanged();
        return;
    }

    if (addBtnRect().contains (pt))
    {
        static constexpr uint32_t extraColours[] = { 0xff34d399, 0xfffbbf24, 0xff60a5fa, 0xfffb7185 };
        if (onBeforeEdit) onBeforeEdit();
        proc.modifyModel ([&] (tw::ProjectModel& m)
        {
            if (m.tracks.size() >= 7) return;
            int n = (int) m.tracks.size() + 1;
            uint32_t c = extraColours[(size_t) (n % 4)];
            int idx = m.addTrack ("Synth " + std::to_string (n), c, tw::VoicePreset::SmoothLead, false);
            m.activeTrackIndex = idx;
        });
        syncFromProcessor();
        if (onTracksChanged) onTracksChanged();
        return;
    }

    for (int i = 0; i < (int) snap.tracks.size(); ++i)
    {
        if (soloRect (i).contains (pt))
        {
            proc.modifyModel ([i] (tw::ProjectModel& m) { m.tracks[(size_t) i].solo = ! m.tracks[(size_t) i].solo; });
            syncFromProcessor();
            if (onTracksChanged) onTracksChanged();
            return;
        }
        if (muteRect (i).contains (pt))
        {
            proc.modifyModel ([i] (tw::ProjectModel& m) { m.tracks[(size_t) i].muted = ! m.tracks[(size_t) i].muted; });
            syncFromProcessor();
            if (onTracksChanged) onTracksChanged();
            return;
        }
        if (volRect (i).expanded (2, 4).contains (pt))
        {
            draggingVolTrack = i;
            updateTrackVolumeFromX (i, pt.x);
            return;
        }
        if (cardRect (i).contains (pt) && e.mods.isPopupMenu())
        {
            juce::PopupMenu menu;
            const bool canDelete = ! snap.tracks[(size_t) i].isChordTrack && snap.tracks.size() > 1;
            menu.addItem (1, "Clear notes on this track", ! snap.tracks[(size_t) i].notes.empty());
            menu.addItem (2, "Delete track", canDelete);
            menu.showMenuAsync (juce::PopupMenu::Options().withTargetScreenArea ({ e.getScreenX(), e.getScreenY(), 1, 1 }),
                                [this, i] (int r)
            {
                if (r == 0) return;
                if (onBeforeEdit) onBeforeEdit();
                proc.modifyModel ([i, r] (tw::ProjectModel& m)
                {
                    if (i >= (int) m.tracks.size()) return;
                    if (r == 1) m.tracks[(size_t) i].notes.clear();
                    else
                    {
                        m.tracks.erase (m.tracks.begin() + i);
                        m.activeTrackIndex = juce::jlimit (0, (int) m.tracks.size() - 1, m.activeTrackIndex >= i ? m.activeTrackIndex - 1 : m.activeTrackIndex);
                    }
                });
                syncFromProcessor();
                if (onTracksChanged) onTracksChanged();
            });
            return;
        }
        if (cardRect (i).contains (pt))
        {
            proc.modifyModel ([i] (tw::ProjectModel& m) { m.activeTrackIndex = i; });
            syncFromProcessor();
            if (onTrackSelectionChanged) onTrackSelectionChanged();
            return;
        }
    }
}

void TrackSidebar::mouseDrag (const juce::MouseEvent& e)
{
    if (draggingVolTrack >= 0)
        updateTrackVolumeFromX (draggingVolTrack, e.x);
}

// =========================================================================
// ChordMapEditor
// =========================================================================
ChordMapEditor::ChordMapEditor (ChordMapProcessor& p)
    : AudioProcessorEditor (&p),
      proc (p),
      sidebar (p, fonts),
      pianoRoll (p, fonts),
      bubblePalette (p, fonts)
{
    setLookAndFeel (&lnf);
    setSize (1240, 780);
    setResizable (true, true);
    setResizeLimits (980, 620, 1920, 1200);

    auto styleBtn = [&] (juce::TextButton& b, juce::Colour bg, juce::Colour txt)
    {
        b.setColour (juce::TextButton::buttonColourId, bg);
        b.setColour (juce::TextButton::buttonOnColourId, twui::col::teal);
        b.setColour (juce::TextButton::textColourOffId, txt);
        b.setColour (juce::TextButton::textColourOnId, twui::col::bgDeep);
        addAndMakeVisible (b);
    };

    styleBtn (rewindBtn, twui::col::card, twui::col::ink);
    styleBtn (playBtn,   twui::col::card, twui::col::ink);
    styleBtn (loopBtn,   twui::col::card, twui::col::sub);
    styleBtn (syncBtn,   twui::col::card, twui::col::sub);
    styleBtn (matchBtn,  twui::col::teal, twui::col::bgDeep);
    styleBtn (soundBtn,  twui::col::card, twui::col::ink);

    loopBtn.setClickingTogglesState (true);
    syncBtn.setClickingTogglesState (true);
    soundBtn.setClickingTogglesState (true);

    rewindBtn.onClick = [this] { proc.rewindTransport(); };
    playBtn.onClick = [this]
    {
        bool next = ! proc.isPlayingNow();
        proc.setInternalPlaying (next);
        playBtn.setButtonText (next ? "Pause" : "Play");
    };
    loopBtn.onClick = [this] { proc.setLooping (loopBtn.getToggleState()); };
    syncBtn.onClick = [this]
    {
        bool on = syncBtn.getToggleState();
        proc.modifyModel ([on] (tw::ProjectModel& m) { m.syncToHost = on; });
    };
    soundBtn.onClick = [this]
    {
        bool on = soundBtn.getToggleState();
        soundBtn.setButtonText (on ? "Sound On" : "Sound Off");
        proc.modifyModel ([on] (tw::ProjectModel& m) { m.builtInSound = on; });
    };
    matchBtn.onClick = [this]
    {
        bool show = ! bubblePalette.isVisible();
        setBubblePaletteVisible (show, pianoRoll.getSelectedNoteIds());
    };

    // BPM Slider
    bpmSlider.setSliderStyle (juce::Slider::LinearBar);
    bpmSlider.setRange (70.0, 175.0, 1.0);
    bpmSlider.setTextValueSuffix (" BPM");
    bpmSlider.setColour (juce::Slider::trackColourId, twui::col::cardHover);
    bpmSlider.setColour (juce::Slider::backgroundColourId, twui::col::card);
    bpmSlider.setColour (juce::Slider::textBoxTextColourId, twui::col::ink);
    bpmSlider.setColour (juce::Slider::textBoxOutlineColourId, twui::col::border);
    bpmSlider.onValueChange = [this]
    {
        double v = bpmSlider.getValue();
        proc.modifyModel ([v] (tw::ProjectModel& m) { m.bpm = v; });
    };
    addAndMakeVisible (bpmSlider);

    // Master Volume Slider
    masterVolSlider.setSliderStyle (juce::Slider::LinearHorizontal);
    masterVolSlider.setTextBoxStyle (juce::Slider::NoTextBox, true, 0, 0);
    masterVolSlider.setRange (0.0, 1.0, 0.01);
    masterVolSlider.onValueChange = [this]
    {
        float v = (float) masterVolSlider.getValue();
        proc.modifyModel ([v] (tw::ProjectModel& m) { m.masterVolume = v; });
    };
    addAndMakeVisible (masterVolSlider);

    // Key & Scale Dropdowns
    for (int i = 0; i < 12; ++i)
        keyBox.addItem (tw::pitchClassName (i), i + 1);
    keyBox.onChange = [this]
    {
        int r = keyBox.getSelectedId() - 1;
        if (r >= 0)
        {
            proc.modifyModel ([r] (tw::ProjectModel& m) { m.keyRoot = r; });
            pianoRoll.syncFromProcessor();
            if (bubblePalette.isVisible()) bubblePalette.refreshMatches (pianoRoll.getSelectedNoteIds());
        }
    };
    addAndMakeVisible (keyBox);

    for (int i = 0; i < (int) tw::ScaleType::Count; ++i)
        scaleBox.addItem (tw::scaleName (static_cast<tw::ScaleType> (i)), i + 1);
    scaleBox.onChange = [this]
    {
        int s = scaleBox.getSelectedId() - 1;
        if (s >= 0)
        {
            proc.modifyModel ([s] (tw::ProjectModel& m) { m.scaleType = static_cast<tw::ScaleType> (s); });
            pianoRoll.syncFromProcessor();
            if (bubblePalette.isVisible()) bubblePalette.refreshMatches (pianoRoll.getSelectedNoteIds());
        }
    };
    addAndMakeVisible (scaleBox);

    barsBox.addItem ("4 Bars", 1);
    barsBox.addItem ("8 Bars", 2);
    barsBox.onChange = [this]
    {
        int b = (barsBox.getSelectedId() == 2) ? 8 : 4;
        proc.modifyModel ([b] (tw::ProjectModel& m) { m.setNumBars (b); });
        pianoRoll.syncFromProcessor();
        if (bubblePalette.isVisible()) bubblePalette.refreshMatches (pianoRoll.getSelectedNoteIds());
    };
    addAndMakeVisible (barsBox);

    quantBox.addItem ("1/4", 1);
    quantBox.addItem ("1/8", 2);
    quantBox.addItem ("1/16", 3);
    quantBox.onChange = [this]
    {
        double q = (quantBox.getSelectedId() == 1) ? 1.0 : (quantBox.getSelectedId() == 2 ? 0.5 : 0.25);
        proc.modifyModel ([q] (tw::ProjectModel& m) { m.quantizeBeats = q; });
        pianoRoll.syncFromProcessor();
    };
    addAndMakeVisible (quantBox);

    // Core components
    addAndMakeVisible (sidebar);
    addAndMakeVisible (pianoRoll);
    addChildComponent (bubblePalette); // hidden until Find Matching Chords clicked

    sidebar.onTrackSelectionChanged = [this]
    {
        pianoRoll.syncFromProcessor();
        pianoRoll.centerOnActiveTrack();
        if (bubblePalette.isVisible())
            bubblePalette.refreshMatches();
    };

    sidebar.onTracksChanged = [this]
    {
        pianoRoll.syncFromProcessor();
        rebuildDragTiles();
        resized();
    };

    pianoRoll.onFindMatchingChords = [this] (const std::vector<int>& sel)
    {
        setBubblePaletteVisible (true, sel);
    };

    pianoRoll.onModelEdited = [this]
    {
        for (auto& t : dragTiles) t->repaint();
    };

    bubblePalette.onCloseRequested = [this]
    {
        setBubblePaletteVisible (false);
    };

    sidebar.onBeforeEdit = [this] { pianoRoll.pushUndo(); };

    pianoRoll.onEmptyChordSlotClicked = [this] (int bar)
    {
        setBubblePaletteVisible (true, pianoRoll.getSelectedNoteIds());
        bubblePalette.setTargetBar (bar);
    };

    bubblePalette.onPlaceChordAtBar = [this] (int barIdx, const tw::ChordSpec& ch)
    {
        pianoRoll.pushUndo();
        proc.modifyModel ([&] (tw::ProjectModel& m) { m.setChordAtBar (barIdx, ch, 0); });
        pianoRoll.syncFromProcessor();
        for (auto& t : dragTiles) t->repaint();
    };

    syncTopControls();
    rebuildDragTiles();
    resized();
    startTimerHz (30);
}

ChordMapEditor::~ChordMapEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void ChordMapEditor::setBubblePaletteVisible (bool show, const std::vector<int>& selectedNoteIds)
{
    if (show)
    {
        bubblePalette.refreshMatches (selectedNoteIds);
        bubblePalette.setVisible (true);
        bubblePalette.toFront (false);
    }
    else
    {
        bubblePalette.setVisible (false);
    }
    matchBtn.setButtonText (show ? "Hide Chords" : "Find Matching Chords");
    repaint();
}

void ChordMapEditor::addEmptyTrackForQA()
{
    proc.modifyModel ([] (tw::ProjectModel& m)
    {
        m.activeTrackIndex = m.addTrack ("Synth 5", 0xff34d399, tw::VoicePreset::SmoothLead, false);
    });
    sidebar.syncFromProcessor();
    rebuildDragTiles();
    resized();
    pianoRoll.syncFromProcessor();
    pianoRoll.centerOnActiveTrack();
}

void ChordMapEditor::selectTrackForQA (int trackIndex)
{
    proc.modifyModel ([trackIndex] (tw::ProjectModel& m)
    {
        m.activeTrackIndex = std::clamp (trackIndex, 0, std::max (0, (int) m.tracks.size() - 1));
    });
    sidebar.syncFromProcessor();
    pianoRoll.syncFromProcessor();
    pianoRoll.centerOnActiveTrack();
}

void ChordMapEditor::forceRefreshUI()
{
    syncTopControls();
    sidebar.syncFromProcessor();
    pianoRoll.syncFromProcessor();
    pianoRoll.setPlayheadBeat (proc.getPlayheadBeat());
    for (auto& t : dragTiles) t->repaint();
    repaint();
}

void ChordMapEditor::syncTopControls()
{
    auto snap = proc.getModelSnapshot();
    loopBtn.setToggleState (proc.isLooping(), juce::dontSendNotification);
    syncBtn.setToggleState (snap.syncToHost, juce::dontSendNotification);
    soundBtn.setToggleState (snap.builtInSound, juce::dontSendNotification);
    soundBtn.setButtonText (snap.builtInSound ? "Sound On" : "Sound Off");
    bpmSlider.setValue (snap.bpm, juce::dontSendNotification);
    masterVolSlider.setValue (snap.masterVolume, juce::dontSendNotification);
    keyBox.setSelectedId (snap.keyRoot + 1, juce::dontSendNotification);
    scaleBox.setSelectedId ((int) snap.scaleType + 1, juce::dontSendNotification);
    barsBox.setSelectedId (snap.numBars >= 8 ? 2 : 1, juce::dontSendNotification);
    quantBox.setSelectedId (snap.quantizeBeats >= 0.9 ? 1 : (snap.quantizeBeats >= 0.45 ? 2 : 3), juce::dontSendNotification);
}

void ChordMapEditor::rebuildDragTiles()
{
    dragTiles.clear();
    auto snap = proc.getModelSnapshot();
    for (int i = 0; i < (int) snap.tracks.size(); ++i)
    {
        const auto& tr = snap.tracks[(size_t) i];
        auto tile = std::make_unique<MidiDragTile> (proc, fonts, i, juce::String (tr.name), juce::Colour (tr.colourARGB));
        addAndMakeVisible (*tile);
        dragTiles.push_back (std::move (tile));
    }
    auto allTile = std::make_unique<MidiDragTile> (proc, fonts, -1, "All Tracks", twui::col::teal);
    addAndMakeVisible (*allTile);
    dragTiles.push_back (std::move (allTile));
}

bool ChordMapEditor::keyPressed (const juce::KeyPress& key)
{
    // keys typed while another part of the window has focus still edit the piano roll
    if (key == juce::KeyPress::spaceKey) { playBtn.triggerClick(); return true; }
    return pianoRoll.keyPressed (key);
}

void ChordMapEditor::timerCallback()
{
    pianoRoll.setPlayheadBeat (proc.getPlayheadBeat());
    playBtn.setButtonText (proc.isPlayingNow() ? "Pause" : "Play");

    uint32_t v = proc.getModelVersion();
    if (v != lastModelVersion)
    {
        lastModelVersion = v;
        sidebar.syncFromProcessor();
        pianoRoll.syncFromProcessor();
    }
}

void ChordMapEditor::paint (juce::Graphics& g)
{
    g.fillAll (twui::col::bg);

    // Top bar background
    auto topR = juce::Rectangle<int> (0, 0, getWidth(), TopBarH);
    g.setColour (twui::col::panel);
    g.fillRect (topR);
    g.setColour (twui::col::border);
    g.drawHorizontalLine (TopBarH - 1, 0.0f, (float) getWidth());

    // Brand mark on top-left
    {
        float lx = 14.0f, ly = 15.0f;
        g.setColour (twui::col::teal);
        g.fillEllipse (lx, ly + 8.0f, 10.0f, 10.0f);
        g.setColour (twui::col::magenta);
        g.fillEllipse (lx + 8.0f, ly + 2.0f, 13.0f, 13.0f);
        g.setColour (twui::col::sky);
        g.fillEllipse (lx + 10.0f, ly + 15.0f, 8.0f, 8.0f);

        g.setColour (twui::col::sub);
        g.setFont (fonts.caps (9.0f));
        g.drawText ("TOKENWISE", 42, 12, 120, 12, juce::Justification::centredLeft);

        g.setColour (twui::col::ink);
        g.setFont (fonts.blk (15.5f));
        g.drawText ("ChordMap", 42, 24, 120, 20, juce::Justification::centredLeft);
    }

    // Bottom bar background (Drag-to-DAW MIDI Tiles)
    auto botR = juce::Rectangle<int> (0, getHeight() - BottomBarH, getWidth(), BottomBarH);
    g.setColour (twui::col::panel);
    g.fillRect (botR);
    g.setColour (twui::col::border);
    g.drawHorizontalLine (botR.getY(), 0.0f, (float) getWidth());

    g.setColour (twui::col::sub);
    g.setFont (fonts.caps (9.5f));
    g.drawText ("DRAG MIDI", 14, botR.getY() + 14, 100, 14, juce::Justification::centredLeft);
    g.setColour (twui::col::dim);
    g.setFont (fonts.med (10.5f));
    g.drawText ("Drop straight into DAW", 14, botR.getY() + 30, 140, 14, juce::Justification::centredLeft);
}

void ChordMapEditor::resized()
{
    const int w = getWidth();
    const int h = getHeight();

    // Top bar layout
    int y = 14;
    int bh = 30;
    int x = 158;

    rewindBtn.setBounds (x, y, 32, bh); x += 36;
    playBtn.setBounds   (x, y, 54, bh); x += 58;
    loopBtn.setBounds   (x, y, 48, bh); x += 54;
    syncBtn.setBounds   (x, y, 74, bh); x += 82;
    bpmSlider.setBounds (x, y, 82, bh); x += 92;

    keyBox.setBounds    (x, y, 58, bh);  x += 64;
    scaleBox.setBounds  (x, y, 124, bh); x += 130;
    barsBox.setBounds   (x, y, 72, bh);  x += 78;
    quantBox.setBounds  (x, y, 60, bh);  x += 68;

    // Right-aligned primary CTA + Sound + Master Vol
    int rx = w - 14;
    masterVolSlider.setBounds (rx - 76, y + 4, 76, bh - 8); rx -= 84;
    soundBtn.setBounds        (rx - 78, y, 78, bh);         rx -= 88;
    matchBtn.setBounds        (rx - 168, y, 168, bh);

    // Main workspace
    int mainY = TopBarH;
    int mainH = h - TopBarH - BottomBarH;
    sidebar.setBounds   (0, mainY, SidebarW, mainH);
    pianoRoll.setBounds (SidebarW, mainY, w - SidebarW, mainH);

    // Bubble palette overlays the Piano Roll grid while keeping the Chord Progression Lane visible above!
    bubblePalette.setBounds (SidebarW, mainY + PianoRollComponent::ChordLaneH,
                             w - SidebarW, mainH - PianoRollComponent::ChordLaneH);

    // Bottom bar drag tiles
    int tileStartX = 160;
    int tileAreaW = std::max (200, w - tileStartX - 14);
    int nTiles = std::max (1, (int) dragTiles.size());
    int gap = 10;
    int tileW = std::min (190, (tileAreaW - (nTiles - 1) * gap) / nTiles);
    int tileY = h - BottomBarH + 10;
    int tileH = BottomBarH - 20;

    for (int i = 0; i < (int) dragTiles.size(); ++i)
    {
        dragTiles[(size_t) i]->setBounds (tileStartX + i * (tileW + gap), tileY, tileW, tileH);
    }
}
