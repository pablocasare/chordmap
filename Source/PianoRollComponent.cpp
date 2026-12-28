#include "PianoRollComponent.h"
#include <algorithm>
#include <cmath>

PianoRollComponent::PianoRollComponent (ChordMapProcessor& processor, const twui::Fonts& f)
    : proc (processor), fonts (f)
{
    setWantsKeyboardFocus (true);
    syncFromProcessor();
    centerOnActiveTrack();
}

void PianoRollComponent::syncFromProcessor()
{
    cachedModel = proc.getModelSnapshot();
    repaint();
}

void PianoRollComponent::centerOnActiveTrack()
{
    const auto* tr = cachedModel.activeTrack();
    if (! tr) return;

    float targetMid = 64.0f;
    if (! tr->notes.empty())
    {
        int lo = 127, hi = 0;
        for (const auto& n : tr->notes)
        {
            lo = std::min (lo, n.pitch);
            hi = std::max (hi, n.pitch);
        }
        targetMid = 0.5f * (float) (lo + hi);
    }
    else if (tr->preset == tw::VoicePreset::WarmSubBass)
    {
        targetMid = 42.0f;
    }

    float visRows = std::max (12.0f, gridBounds().getHeight() / RowH);
    scrollTopMidi = targetMid + visRows * 0.5f;
    clampScroll();
    repaint();
}

void PianoRollComponent::setPlayheadBeat (double beat)
{
    if (std::abs (beat - playheadBeat) > 0.002)
    {
        playheadBeat = beat;
        repaint();
    }
}

juce::Rectangle<float> PianoRollComponent::chordRemoveRect (int bar) const
{
    const float bx2 = beatToX ((bar + 1) * 4.0);
    return { bx2 - 26.0f, 22.0f, 18.0f, 18.0f };
}

juce::Rectangle<float> PianoRollComponent::hintBarBounds() const
{
    auto gb = gridBounds();
    return gb.removeFromBottom (26.0f);
}

void PianoRollComponent::pushUndo()
{
    undoStack.push_back (proc.getModelSnapshot());
    if (undoStack.size() > 100) undoStack.erase (undoStack.begin());
    redoStack.clear();
}

void PianoRollComponent::undo()
{
    if (undoStack.empty()) return;
    redoStack.push_back (proc.getModelSnapshot());
    auto snap = undoStack.back();
    undoStack.pop_back();
    proc.modifyModel ([&] (tw::ProjectModel& m) { m = snap; });
    selectedNoteIds.clear();
    syncFromProcessor();
    if (onModelEdited) onModelEdited();
}

void PianoRollComponent::redo()
{
    if (redoStack.empty()) return;
    undoStack.push_back (proc.getModelSnapshot());
    auto snap = redoStack.back();
    redoStack.pop_back();
    proc.modifyModel ([&] (tw::ProjectModel& m) { m = snap; });
    selectedNoteIds.clear();
    syncFromProcessor();
    if (onModelEdited) onModelEdited();
}

void PianoRollComponent::deleteSelected()
{
    if (selectedNoteIds.empty()) return;
    pushUndo();
    auto ids = selectedNoteIds;
    proc.modifyModel ([&] (tw::ProjectModel& m) { for (int id : ids) m.removeNoteById (m.activeTrackIndex, id); });
    selectedNoteIds.clear();
    hoverNoteId = -1;
    syncFromProcessor();
    if (onModelEdited) onModelEdited();
}

void PianoRollComponent::moveSelected (int semitones)
{
    if (selectedNoteIds.empty()) return;
    pushUndo();
    auto ids = selectedNoteIds;
    const bool octave = std::abs (semitones) == 12;
    proc.modifyModel ([&] (tw::ProjectModel& m)
    {
        if (m.lockToKey && ! octave)
        {
            if (auto* tr = m.activeTrack())
                for (auto& n : tr->notes)
                    if (std::find (ids.begin(), ids.end(), n.id) != ids.end())
                        n.pitch = m.stepInScale (n.pitch, semitones);
        }
        else
            m.transposeNotes (m.activeTrackIndex, ids, semitones);
    });
    syncFromProcessor();
    if (const auto* tr = cachedModel.activeTrack())
        for (const auto& n : tr->notes)
            if (n.id == ids.front()) { proc.auditionPitch (n.pitch, tr->preset, 0.25f); break; }
    if (onModelEdited) onModelEdited();
}

// Right-click / right-drag over notes deletes them, like FL Studio's piano roll.
void PianoRollComponent::eraseAt (juce::Point<float> pt)
{
    bool isEdge = false;
    int nid = hitTestNote (pt, isEdge);
    if (nid < 0) return;
    if (! eraseDidSomething) { pushUndo(); eraseDidSomething = true; }
    proc.modifyModel ([&] (tw::ProjectModel& m) { m.removeNoteById (m.activeTrackIndex, nid); });
    selectedNoteIds.erase (std::remove (selectedNoteIds.begin(), selectedNoteIds.end(), nid), selectedNoteIds.end());
    hoverNoteId = -1;
    syncFromProcessor();
}

bool PianoRollComponent::keyPressed (const juce::KeyPress& key)
{
    if (const auto* at = cachedModel.activeTrack(); at != nullptr && at->isChordTrack)
    {
        const auto m = key.getModifiers();
        if (! (m.isCommandDown() && (key.getKeyCode() == 'Z' || key.getKeyCode() == 'z' || key.getKeyCode() == 'Y' || key.getKeyCode() == 'y')))
            return false;
    }
    const auto mods = key.getModifiers();
    const int code = key.getKeyCode();
    if (code == juce::KeyPress::deleteKey || code == juce::KeyPress::backspaceKey) { deleteSelected(); return true; }
    if (mods.isCommandDown() && (code == 'Z' || code == 'z'))
    {
        if (mods.isShiftDown()) redo(); else undo();
        return true;
    }
    if (mods.isCommandDown() && (code == 'Y' || code == 'y')) { redo(); return true; }
    if (mods.isCommandDown() && (code == 'A' || code == 'a'))
    {
        selectedNoteIds.clear();
        if (const auto* tr = cachedModel.activeTrack())
            for (const auto& n : tr->notes) selectedNoteIds.push_back (n.id);
        repaint();
        return true;
    }
    if (code == juce::KeyPress::upKey)   { moveSelected (mods.isShiftDown() ? 12 : 1);  return true; }
    if (code == juce::KeyPress::downKey) { moveSelected (mods.isShiftDown() ? -12 : -1); return true; }
    if (code == juce::KeyPress::escapeKey) { selectedNoteIds.clear(); repaint(); return true; }
    return false;
}

juce::Rectangle<float> PianoRollComponent::gridBounds() const
{
    return { (float) KeyColW, (float) ChordLaneH,
             std::max (10.0f, (float) getWidth() - (float) KeyColW),
             std::max (10.0f, (float) getHeight() - (float) ChordLaneH) };
}

juce::Rectangle<float> PianoRollComponent::chordLaneBounds() const
{
    return { (float) KeyColW, 0.0f,
             std::max (10.0f, (float) getWidth() - (float) KeyColW),
             (float) ChordLaneH };
}

juce::Rectangle<float> PianoRollComponent::keysBounds() const
{
    return { 0.0f, (float) ChordLaneH,
             (float) KeyColW,
             std::max (10.0f, (float) getHeight() - (float) ChordLaneH) };
}

float PianoRollComponent::beatToX (double beat) const
{
    auto gb = gridBounds();
    double total = std::max (4.0, cachedModel.totalBeats());
    return gb.getX() + (float) (beat / total) * gb.getWidth();
}

double PianoRollComponent::xToBeat (float x) const
{
    auto gb = gridBounds();
    double total = std::max (4.0, cachedModel.totalBeats());
    return std::clamp ((double) (x - gb.getX()) / (double) gb.getWidth() * total, 0.0, total);
}

float PianoRollComponent::pitchToY (int midiPitch) const
{
    auto gb = gridBounds();
    return gb.getY() + (scrollTopMidi - (float) midiPitch) * RowH;
}

int PianoRollComponent::yToPitch (float y) const
{
    auto gb = gridBounds();
    float p = scrollTopMidi - (y - gb.getY()) / RowH;
    return std::clamp ((int) std::floor (p + 0.001f), MinMidi, MaxMidi);
}

double PianoRollComponent::snapBeat (double beat) const
{
    double q = std::max (0.125, cachedModel.quantizeBeats);
    return std::floor (beat / q + 0.0001) * q;
}

int PianoRollComponent::barAtX (float x) const
{
    double beat = xToBeat (x);
    return std::clamp ((int) (beat / 4.0), 0, std::max (0, cachedModel.numBars - 1));
}

juce::Rectangle<float> PianoRollComponent::noteRect (const tw::MidiNote& n) const
{
    float x1 = beatToX (n.startBeat);
    float x2 = beatToX (n.startBeat + n.lengthBeats);
    float y  = pitchToY (n.pitch);
    return { x1 + 1.0f, y + 1.5f, std::max (6.0f, x2 - x1 - 2.0f), RowH - 3.0f };
}

int PianoRollComponent::hitTestNote (juce::Point<float> pt, bool& isRightEdge) const
{
    isRightEdge = false;
    const auto* tr = cachedModel.activeTrack();
    if (! tr) return -1;

    for (int i = (int) tr->notes.size() - 1; i >= 0; --i)
    {
        auto r = noteRect (tr->notes[(size_t) i]);
        if (r.expanded (1.0f, 1.0f).contains (pt))
        {
            isRightEdge = (pt.x >= r.getRight() - 8.0f && r.getWidth() > 12.0f);
            return tr->notes[(size_t) i].id;
        }
    }
    return -1;
}

bool PianoRollComponent::isSelected (int noteId) const
{
    return std::find (selectedNoteIds.begin(), selectedNoteIds.end(), noteId) != selectedNoteIds.end();
}

void PianoRollComponent::clampScroll()
{
    float visRows = std::max (10.0f, gridBounds().getHeight() / RowH);
    float minTop = (float) MinMidi + visRows - 1.0f;
    float maxTop = (float) MaxMidi;
    scrollTopMidi = std::clamp (scrollTopMidi, std::min (minTop, maxTop), maxTop);
}

void PianoRollComponent::resized()
{
    clampScroll();
}

void PianoRollComponent::paint (juce::Graphics& g)
{
    auto gb = gridBounds();
    auto cb = chordLaneBounds();
    auto kb = keysBounds();

    g.fillAll (twui::col::bgDeep);

    // -----------------------------------------------------------------
    // 1. Top-left corner header ("CHORDS")
    // -----------------------------------------------------------------
    {
        auto corner = juce::Rectangle<float> (0.0f, 0.0f, (float) KeyColW, (float) ChordLaneH);
        g.setColour (twui::col::panel);
        g.fillRect (corner);
        g.setColour (twui::col::border);
        g.drawHorizontalLine (ChordLaneH - 1, 0.0f, (float) getWidth());
        g.drawVerticalLine (KeyColW - 1, 0.0f, (float) getHeight());

        g.setColour (twui::col::dim);
        g.setFont (fonts.caps (8.5f));
        g.drawText ("CHORDS", juce::Rectangle<float> (0.0f, 18.0f, (float) KeyColW, 32.0f), juce::Justification::centred);
        g.drawText ("TENSION", juce::Rectangle<float> (0.0f, 56.0f, (float) KeyColW, 20.0f), juce::Justification::centred);
    }

    // -----------------------------------------------------------------
    // 2. Chord Progression Lane + Bar Ruler
    // -----------------------------------------------------------------
    {
        g.setColour (twui::col::panel);
        g.fillRect (cb);

        // Bar ruler ticks & numbers
        for (int bar = 0; bar < cachedModel.numBars; ++bar)
        {
            float bx1 = beatToX (bar * 4.0);
            float bx2 = beatToX ((bar + 1) * 4.0);

            g.setColour (twui::col::gridBar);
            g.drawVerticalLine ((int) bx1, 0.0f, (float) ChordLaneH);

            g.setColour (twui::col::sub);
            g.setFont (fonts.mon (9.5f));
            g.drawText ("BAR " + juce::String (bar + 1), (int) bx1 + 6, 2, 54, 14, juce::Justification::left);

            // Empty slot subtle frame
            auto slotR = juce::Rectangle<float> (bx1 + 4.0f, 18.0f, (bx2 - bx1) - 8.0f, 32.0f);
            bool isDrop = (bar == dropHighlightBar);
            g.setColour (isDrop ? twui::col::teal.withAlpha (0.22f) : twui::col::bgDeep.withAlpha (0.65f));
            g.fillRoundedRectangle (slotR, 6.0f);
            g.setColour (isDrop ? twui::col::teal : twui::col::border.withAlpha (0.65f));
            g.drawRoundedRectangle (slotR, 6.0f, isDrop ? 2.0f : 1.0f);

            if (isDrop)
            {
                g.setColour (twui::col::teal);
                g.setFont (fonts.bld (11.0f));
                g.drawText ("Drop Chord Here", slotR, juce::Justification::centred);
            }
            else if (! cachedModel.chordAtBeat (bar * 4.0 + 0.01).has_value())
            {
                g.setColour (bar == hoverBar ? twui::col::teal : twui::col::dim);
                g.setFont (fonts.med (11.0f));
                g.drawText ("+ Add chord", slotR, juce::Justification::centred);
            }
        }

        // Draw placed chord blocks
        for (const auto& slot : cachedModel.progression)
        {
            float x1 = beatToX (slot.startBeat) + 4.0f;
            float x2 = beatToX (slot.startBeat + slot.lengthBeats) - 4.0f;
            auto r = juce::Rectangle<float> (x1, 18.0f, std::max (24.0f, x2 - x1), 32.0f);

            auto catCol = twui::col::forCategory (tw::chordCategory (slot.chord.quality));
            int slotBar = (int) (slot.startBeat / 4.0);
            bool isDrop = (slotBar == dropHighlightBar);
            bool isHov  = (slotBar == hoverBar);

            juce::ColourGradient cg (catCol.withAlpha (isDrop ? 0.45f : (isHov ? 0.30f : 0.20f)),
                                     r.getX(), r.getY(),
                                     catCol.withAlpha (0.08f),
                                     r.getX(), r.getBottom(), false);
            g.setGradientFill (cg);
            g.fillRoundedRectangle (r, 6.0f);

            // Top color strip
            g.setColour (catCol);
            g.fillRoundedRectangle (r.getX(), r.getY(), r.getWidth(), 3.0f, 1.5f);

            g.setColour (isDrop ? twui::col::ink : catCol.withAlpha (0.85f));
            g.drawRoundedRectangle (r.reduced (0.5f), 6.0f, isDrop ? 2.0f : 1.1f);

            juce::String cname (tw::chordDisplayName (slot.chord));
            g.setColour (twui::col::ink);
            g.setFont (fonts.bld (13.5f));
            g.drawText (cname, r.withTrimmedLeft (10.0f), juce::Justification::centredLeft);

            if (isHov)
            {
                auto xr = chordRemoveRect (slotBar);
                g.setColour (twui::col::bgDeep.withAlpha (0.85f));
                g.fillEllipse (xr);
                g.setColour (twui::col::ink);
                g.drawLine (xr.getX() + 5.5f, xr.getY() + 5.5f, xr.getRight() - 5.5f, xr.getBottom() - 5.5f, 1.6f);
                g.drawLine (xr.getRight() - 5.5f, xr.getY() + 5.5f, xr.getX() + 5.5f, xr.getBottom() - 5.5f, 1.6f);
            }
            else if (slot.inversion > 0)
            {
                juce::String invTxt = (slot.inversion == 1) ? "1st inv" : "2nd inv";
                g.setColour (catCol.brighter (0.3f));
                g.setFont (fonts.mon (9.0f));
                g.drawText (invTxt, r.withTrimmedRight (8.0f), juce::Justification::centredRight);
            }
        }

        // Tension curve (how tense each chord feels against the key)
        {
            const float ty = 56.0f, th = 20.0f;
            auto ten = cachedModel.tensionPerBar();
            juce::Path line, area;
            bool started = false;
            float lastX = 0.0f;
            std::vector<juce::Point<float>> pts;
            for (int bar = 0; bar < (int) ten.size(); ++bar)
            {
                if (ten[(size_t) bar] < 0.0f) continue;
                const float x = beatToX (bar * 4.0 + 2.0);
                const float v = juce::jlimit (0.0f, 1.0f, (ten[(size_t) bar] - 0.08f) / 0.55f);   // stretch the musical range
                const float y = ty + th - 2.0f - v * (th - 4.0f);
                pts.push_back ({ x, y });
            }
            if (! pts.empty())
            {
                for (size_t k = 0; k < pts.size(); ++k)
                {
                    auto p = pts[k];
                    if (! started) { line.startNewSubPath (p); area.startNewSubPath (p.x, ty + th); area.lineTo (p); started = true; }
                    else
                    {
                        auto q = pts[k - 1];
                        const float mx = (q.x + p.x) * 0.5f;
                        line.cubicTo (mx, q.y, mx, p.y, p.x, p.y);
                        area.cubicTo (mx, q.y, mx, p.y, p.x, p.y);
                    }
                    lastX = p.x;
                }
                area.lineTo (lastX, ty + th);
                area.closeSubPath();
                juce::ColourGradient fillG (twui::col::amber.withAlpha (0.22f), 0.0f, ty, twui::col::teal.withAlpha (0.02f), 0.0f, ty + th, false);
                g.setGradientFill (fillG);
                g.fillPath (area);
                juce::ColourGradient lineG (twui::col::amber, 0.0f, ty, twui::col::teal, 0.0f, ty + th, false);
                g.setGradientFill (lineG);
                g.strokePath (line, juce::PathStrokeType (1.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
                for (auto p : pts)
                {
                    g.setColour (twui::col::panel);
                    g.fillEllipse (p.x - 3.0f, p.y - 3.0f, 6.0f, 6.0f);
                    g.setColour (twui::col::ink.withAlpha (0.85f));
                    g.drawEllipse (p.x - 3.0f, p.y - 3.0f, 6.0f, 6.0f, 1.2f);
                }
            }
            else
            {
                g.setColour (twui::col::dim.withAlpha (0.7f));
                g.setFont (fonts.med (10.5f));
                g.drawText ("Tension curve appears when you add chords", juce::Rectangle<float> (cb.getX() + 8.0f, ty, 300.0f, th), juce::Justification::centredLeft);
            }
        }

        g.setColour (twui::col::border);
        g.drawHorizontalLine (ChordLaneH - 1, cb.getX(), cb.getRight());
    }

    // -----------------------------------------------------------------
    // 3. Piano Roll Grid with Per-Bar Dynamic Harmony Row Highlights
    // -----------------------------------------------------------------
    {
        juce::Graphics::ScopedSaveState ss (g);
        g.reduceClipRegion (gb.toNearestInt());

        int topPitch = std::min (MaxMidi, (int) std::ceil (scrollTopMidi));
        int botPitch = std::max (MinMidi, (int) std::floor (scrollTopMidi - gb.getHeight() / RowH) - 1);

        // Draw each bar's pitch rows with dynamic harmony colors
        for (int bar = 0; bar < cachedModel.numBars; ++bar)
        {
            double barBeat = bar * 4.0;
            float bx1 = beatToX (barBeat);
            float bx2 = beatToX (barBeat + 4.0);
            auto barChord = cachedModel.chordAtBeat (barBeat + 0.01);

            for (int p = botPitch; p <= topPitch; ++p)
            {
                float y = pitchToY (p);
                auto rowR = juce::Rectangle<float> (bx1, y, bx2 - bx1, RowH);

                bool inScale = tw::isPitchInScale (p, cachedModel.keyRoot, cachedModel.scaleType);
                juce::Colour laneCol = inScale ? twui::col::laneScale : twui::col::laneOut;

                if (barChord.has_value())
                {
                    auto cCol = twui::col::forCategory (tw::chordCategory (barChord->chord.quality));
                    if (tw::isPitchChordRoot (p, barChord->chord))
                    {
                        laneCol = laneCol.interpolatedWith (cCol, 0.14f);
                    }
                    else if (tw::isPitchInChord (p, barChord->chord))
                    {
                        laneCol = laneCol.interpolatedWith (cCol, 0.06f);
                    }
                }

                g.setColour (laneCol);
                g.fillRect (rowR);

                // Root accent bar + subtle 'R' badge at start of bar
                if (barChord.has_value() && tw::isPitchChordRoot (p, barChord->chord))
                {
                    auto cCol = twui::col::forCategory (tw::chordCategory (barChord->chord.quality));
                    g.setColour (cCol.withAlpha (0.85f));
                    g.fillRect (bx1 + 1.0f, y + 2.0f, 3.0f, RowH - 4.0f);

                    g.setColour (cCol.withAlpha (0.70f));
                    g.setFont (fonts.mon (8.5f));
                    g.drawText ("R", (int) bx1 + 6, (int) y, 12, (int) RowH, juce::Justification::centredLeft);
                }

                // Subtle horizontal row divider
                bool isC = (p % 12) == 0;
                g.setColour (isC ? twui::col::gridBeat : twui::col::gridLine.withAlpha (0.55f));
                g.drawHorizontalLine ((int) (y + RowH), bx1, bx2);
            }
        }

        // Vertical grid lines (sub-beat, beat, bar)
        double q = std::max (0.25, cachedModel.quantizeBeats);
        double totalB = cachedModel.totalBeats();
        for (double b = 0.0; b <= totalB + 0.001; b += q)
        {
            float x = beatToX (b);
            bool isBar  = std::abs (std::fmod (b, 4.0)) < 0.001;
            bool isBeat = std::abs (std::fmod (b, 1.0)) < 0.001;
            g.setColour (isBar ? twui::col::gridBar : (isBeat ? twui::col::gridBeat : twui::col::gridLine.withAlpha (0.45f)));
            g.drawVerticalLine ((int) x, gb.getY(), gb.getBottom());
        }

        // Ghost notes from other audible tracks
        for (int ti = 0; ti < (int) cachedModel.tracks.size(); ++ti)
        {
            if (ti == cachedModel.activeTrackIndex) continue;
            if (! cachedModel.isTrackAudible (ti)) continue;

            const auto& tr = cachedModel.tracks[(size_t) ti];
            juce::Colour ghostCol (tr.colourARGB);
            for (const auto& n : tr.notes)
            {
                // faint thin outlines: other tracks for reference only (they can't be clicked here)
                auto r = noteRect (n).reduced (0.0f, 5.0f);
                if (! r.intersects (gb)) continue;
                g.setColour (ghostCol.withAlpha (0.06f));
                g.fillRoundedRectangle (r, 3.0f);
                g.setColour (ghostCol.withAlpha (0.22f));
                g.drawRoundedRectangle (r.reduced (0.5f), 3.0f, 0.8f);
            }
        }

        // Active track notes
        if (const auto* activeTr = cachedModel.activeTrack())
        {
            juce::Colour trCol (activeTr->colourARGB);
            for (const auto& n : activeTr->notes)
            {
                auto r = noteRect (n);
                if (! r.intersects (gb)) continue;

                bool sel = isSelected (n.id);
                bool hov = (n.id == hoverNoteId);
                float velBright = 0.65f + 0.35f * ((float) n.velocity / 127.0f);

                g.setColour (trCol.withMultipliedBrightness (velBright).withAlpha (sel ? 0.96f : (hov ? 0.92f : 0.84f)));
                g.fillRoundedRectangle (r, 4.5f);

                // Crisp top sheen
                g.setColour (juce::Colours::white.withAlpha (0.22f));
                g.fillRoundedRectangle (r.getX() + 1.5f, r.getY() + 1.0f, std::max (2.0f, r.getWidth() - 3.0f), 2.5f, 1.0f);

                // Border (bright white when selected)
                g.setColour (sel ? juce::Colours::white : trCol.brighter (0.35f));
                g.drawRoundedRectangle (r.reduced (0.5f), 4.5f, sel ? 1.8f : 1.0f);

                // Note name inside wide notes
                if (r.getWidth() >= 28.0f)
                {
                    g.setColour (twui::col::bgDeep.withAlpha (0.90f));
                    g.setFont (fonts.bld (9.5f));
                    g.drawText (tw::midiNoteName (n.pitch), r.reduced (4.0f, 0.0f), juce::Justification::centredLeft, false);
                }
            }
        }

        // Marquee selection box
        if (dragMode == DragMode::Marquee)
        {
            auto mr = juce::Rectangle<float>::leftTopRightBottom (
                std::min (marqueeStart.x, marqueeEnd.x), std::min (marqueeStart.y, marqueeEnd.y),
                std::max (marqueeStart.x, marqueeEnd.x), std::max (marqueeStart.y, marqueeEnd.y));
            g.setColour (twui::col::teal.withAlpha (0.14f));
            g.fillRect (mr);
            g.setColour (twui::col::teal.withAlpha (0.85f));
            g.drawRect (mr, 1.0f);
        }

        // Chords track: explain where chords come from
        if (const auto* tr = cachedModel.activeTrack(); tr != nullptr && tr->isChordTrack)
        {
            auto msg = gb.withSizeKeepingCentre (std::min (gb.getWidth() - 40.0f, 480.0f), 64.0f);
            if (! tr->notes.empty()) msg = msg.withY (gb.getBottom() - 64.0f - 14.0f);
            g.setColour (twui::col::bgDeep.withAlpha (0.88f));
            g.fillRoundedRectangle (msg, 10.0f);
            g.setColour (twui::col::teal.withAlpha (0.5f));
            g.drawRoundedRectangle (msg, 10.0f, 1.0f);
            g.setColour (twui::col::ink);
            g.setFont (fonts.bld (15.0f));
            g.drawText (tr->notes.empty() ? "Add chords in the row above" : "These notes follow the chord row above",
                        msg.withTrimmedBottom (24.0f).translated (0, 4), juce::Justification::centred);
            g.setColour (twui::col::sub);
            g.setFont (fonts.med (11.5f));
            g.drawText ("Click a + slot, or press Suggest. Pick a rhythm with Hold / Stabs / Pump.", msg.withTrimmedTop (34.0f), juce::Justification::centred);
        }
        // Empty track: say what to do
        else if (const auto* tr2 = cachedModel.activeTrack(); tr2 != nullptr && tr2->notes.empty() && dragMode == DragMode::None)
        {
            auto msg = gb.withSizeKeepingCentre (std::min (gb.getWidth() - 40.0f, 460.0f), 64.0f);
            g.setColour (twui::col::bgDeep.withAlpha (0.82f));
            g.fillRoundedRectangle (msg, 10.0f);
            g.setColour (twui::col::teal.withAlpha (0.6f));
            g.drawRoundedRectangle (msg, 10.0f, 1.0f);
            g.setColour (twui::col::ink);
            g.setFont (fonts.bld (15.0f));
            g.drawText ("Click anywhere in the grid to draw a note", msg.withTrimmedBottom (24.0f).translated (0, 4), juce::Justification::centred);
            g.setColour (twui::col::sub);
            g.setFont (fonts.med (11.5f));
            g.drawText (cachedModel.lockToKey ? "Lock to key is on: every note lands in your key"
                                              : "Lighter rows are in your key", msg.withTrimmedTop (34.0f), juce::Justification::centred);
        }

        // Always-visible controls hint (FL Studio style) - not on the chords track, which isn't drawn by hand
        if (const auto* ht = cachedModel.activeTrack(); ht == nullptr || ! ht->isChordTrack)
        {
           #if JUCE_MAC
            const juce::String mod = "Cmd";
           #else
            const juce::String mod = "Ctrl";
           #endif
            auto hb = hintBarBounds();
            g.setColour (twui::col::bgDeep.withAlpha (0.88f));
            g.fillRect (hb);
            g.setColour (twui::col::border);
            g.drawHorizontalLine ((int) hb.getY(), hb.getX(), hb.getRight());
            juce::AttributedString as;
            as.setJustification (juce::Justification::centredLeft);
            as.setWordWrap (juce::AttributedString::none);
            auto add = [&] (const juce::String& k, const juce::String& v)
            {
                as.append (k, fonts.bld (11.5f), twui::col::teal);
                as.append (" " + v + "     ", fonts.med (11.5f), twui::col::ink.withAlpha (0.85f));
            };
            add ("Click", "draw");
            add ("Drag", "move");
            add ("Drag end", "resize");
            add ("Right-click", "delete");
            add ("Shift-drag", "select");
            add ("Del", "delete selected");
            add ("Up/Down", cachedModel.lockToKey ? "step in key" : "pitch");
            add (mod + "+Z", "undo");
            as.draw (g, hb.reduced (10.0f, 0.0f));
        }

        // Glowing Playhead line
        float px = beatToX (playheadBeat);
        g.setColour (twui::col::playhead.withAlpha (0.22f));
        g.fillRect (px - 3.0f, gb.getY(), 6.0f, gb.getHeight());
        g.setColour (twui::col::playhead);
        g.fillRect (px - 0.75f, gb.getY(), 1.5f, gb.getHeight());
    }

    // Playhead cap in Chord Lane ruler
    {
        float px = beatToX (playheadBeat);
        juce::Path tri;
        tri.addTriangle (px - 5.0f, 0.0f, px + 5.0f, 0.0f, px, 8.0f);
        g.setColour (twui::col::playhead);
        g.fillPath (tri);
    }

    // -----------------------------------------------------------------
    // 4. Vertical Piano Keys (Left Column)
    // -----------------------------------------------------------------
    {
        juce::Graphics::ScopedSaveState ss (g);
        g.reduceClipRegion (kb.toNearestInt());

        int topPitch = std::min (MaxMidi, (int) std::ceil (scrollTopMidi));
        int botPitch = std::max (MinMidi, (int) std::floor (scrollTopMidi - gb.getHeight() / RowH) - 1);

        auto firstBarChord = cachedModel.chordAtBeat (playheadBeat);
        if (! firstBarChord.has_value() && ! cachedModel.progression.empty())
            firstBarChord = cachedModel.progression.front();

        for (int p = botPitch; p <= topPitch; ++p)
        {
            float y = pitchToY (p);
            int pc = p % 12;
            bool isBlack = (pc == 1 || pc == 3 || pc == 6 || pc == 8 || pc == 10);
            bool inScale = tw::isPitchInScale (p, cachedModel.keyRoot, cachedModel.scaleType);

            auto keyR = juce::Rectangle<float> (0.0f, y, (float) KeyColW - 1.0f, RowH);
            g.setColour (isBlack ? twui::col::bgDeep : twui::col::panelAlt);
            g.fillRect (keyR);

            if (isBlack)
            {
                g.setColour (juce::Colour (0xff08090b));
                g.fillRoundedRectangle (2.0f, y + 2.0f, (float) KeyColW - 18.0f, RowH - 4.0f, 2.5f);
            }

            // Small dot indicator for chord root / scale tone on the right edge of key
            if (firstBarChord.has_value() && tw::isPitchChordRoot (p, firstBarChord->chord))
            {
                g.setColour (twui::col::forCategory (tw::chordCategory (firstBarChord->chord.quality)));
                g.fillEllipse ((float) KeyColW - 9.0f, y + RowH * 0.5f - 2.5f, 5.0f, 5.0f);
            }
            else if (inScale)
            {
                g.setColour (twui::col::sub.withAlpha (0.45f));
                g.fillEllipse ((float) KeyColW - 8.0f, y + RowH * 0.5f - 1.5f, 3.0f, 3.0f);
            }

            // Note label (always show C octaves + scale tones clearly)
            bool showLabel = (pc == 0) || inScale;
            if (showLabel)
            {
                g.setColour (pc == 0 ? twui::col::ink : twui::col::sub);
                g.setFont (pc == 0 ? fonts.bld (10.0f) : fonts.med (9.5f));
                juce::String lbl = (pc == 0) ? juce::String (tw::midiNoteName (p)) : juce::String (tw::pitchClassName (pc));
                g.drawText (lbl, 5, (int) y, KeyColW - 16, (int) RowH, juce::Justification::centredRight);
            }

            g.setColour (twui::col::border.withAlpha (0.45f));
            g.drawHorizontalLine ((int) (y + RowH), 0.0f, (float) KeyColW);
        }
    }
}

void PianoRollComponent::mouseMove (const juce::MouseEvent& e)
{
    auto pt = e.position;
    if (chordLaneBounds().contains (pt))
    {
        int b = barAtX (pt.x);
        if (b != hoverBar) { hoverBar = b; repaint(); }
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
        return;
    }

    if (hoverBar != -1) { hoverBar = -1; repaint(); }

    if (keysBounds().contains (pt))
    {
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
        return;
    }

    if (gridBounds().contains (pt))
    {
        bool isEdge = false;
        int nid = hitTestNote (pt, isEdge);
        if (nid != hoverNoteId) { hoverNoteId = nid; repaint(); }
        if (nid >= 0)
            setMouseCursor (isEdge ? juce::MouseCursor::LeftRightResizeCursor : juce::MouseCursor::DraggingHandCursor);
        else
            setMouseCursor (juce::MouseCursor::NormalCursor);
    }
}

void PianoRollComponent::mouseDown (const juce::MouseEvent& e)
{
    auto pt = e.position;

    // 1. Chord Progression Lane click
    if (chordLaneBounds().contains (pt))
    {
        int bar = barAtX (pt.x);
        auto ch = cachedModel.chordAtBeat (bar * 4.0 + 0.01);
        if (e.mods.isPopupMenu())
        {
            showChordContextMenu (bar, e.getScreenPosition());
            return;
        }
        if (ch.has_value() && chordRemoveRect (bar).expanded (3.0f).contains (pt))
        {
            pushUndo();
            proc.modifyModel ([&] (tw::ProjectModel& m) { m.removeChordAtBar (bar); });
            syncFromProcessor();
            if (onModelEdited) onModelEdited();
            return;
        }
        if (ch.has_value())
            proc.auditionChord (ch->chord, ch->inversion);
        else if (onEmptyChordSlotClicked)
            onEmptyChordSlotClicked (bar);      // empty bar: open the chord picker aimed at that bar
        return;
    }

    // 2. Piano Keys click -> audition pitch
    if (keysBounds().contains (pt))
    {
        int pitch = yToPitch (pt.y);
        const auto* tr = cachedModel.activeTrack();
        auto preset = tr ? tr->preset : tw::VoicePreset::WarmEPiano;
        proc.auditionPitch (pitch, preset, 0.45f);
        return;
    }

    if (! gridBounds().contains (pt)) return;
    grabKeyboardFocus();
    if (hintBarBounds().contains (pt)) return;
    if (const auto* at = cachedModel.activeTrack(); at != nullptr && at->isChordTrack) return;   // chords come from the chord row

    // Right-click: delete (drag to sweep-delete), like FL Studio.
    // Ctrl/Cmd + right-click opens the menu (transpose, select all, find chords).
    if (e.mods.isPopupMenu())
    {
        if (e.mods.isCommandDown() || e.mods.isAltDown())
        {
            bool isEdge = false;
            int nid = hitTestNote (pt, isEdge);
            if (nid >= 0 && ! isSelected (nid))
                selectedNoteIds = { nid };
            showGridContextMenu (e.getScreenPosition());
            return;
        }
        dragMode = DragMode::Erase;
        eraseDidSomething = false;
        eraseAt (pt);
        return;
    }

    // Shift-drag -> marquee selection
    if (e.mods.isShiftDown())
    {
        dragMode = DragMode::Marquee;
        marqueeStart = marqueeEnd = pt;
        repaint();
        return;
    }

    bool isEdge = false;
    int nid = hitTestNote (pt, isEdge);
    if (nid >= 0)
    {
        if (! isSelected (nid))
            selectedNoteIds = { nid };

        const auto* tr = cachedModel.activeTrack();
        if (tr)
        {
            for (const auto& n : tr->notes)
            {
                if (n.id == nid)
                {
                    dragNoteId = nid;
                    dragStartBeat = xToBeat (pt.x);
                    dragStartPitch = yToPitch (pt.y);
                    dragOrigNoteStart = n.startBeat;
                    dragOrigNoteLen = n.lengthBeats;
                    dragOrigNotePitch = n.pitch;
                    dragMode = isEdge ? DragMode::ResizeNote : DragMode::MoveNotes;
                    pushUndo();
                    dragChanged = false;
                    proc.auditionPitch (n.pitch, tr->preset, 0.25f);
                    break;
                }
            }
        }
        repaint();
        return;
    }

    // Empty grid cell -> draw new quantized note!
    pushUndo();
    int pitch = yToPitch (pt.y);
    if (cachedModel.lockToKey) pitch = cachedModel.snapToScale (pitch);
    double startB = snapBeat (xToBeat (pt.x));
    double lenB = std::max (0.25, cachedModel.quantizeBeats);
    int newId = -1;
    proc.modifyModel ([&] (tw::ProjectModel& m)
    {
        newId = m.addNote (m.activeTrackIndex, pitch, startB, lenB, 96);
    });
    syncFromProcessor();
    if (newId >= 0)
    {
        selectedNoteIds = { newId };
        dragNoteId = newId;
        dragOrigNoteStart = startB;
        dragOrigNoteLen = lenB;
        dragOrigNotePitch = pitch;
        dragMode = DragMode::DrawNote;
        if (const auto* tr = cachedModel.activeTrack())
            proc.auditionPitch (pitch, tr->preset, 0.30f);
        if (onModelEdited) onModelEdited();
    }
}

void PianoRollComponent::mouseDrag (const juce::MouseEvent& e)
{
    auto pt = e.position;
    if (dragMode == DragMode::None) return;

    if (dragMode == DragMode::Erase)
    {
        eraseAt (pt);
        return;
    }
    if (dragMode == DragMode::MoveNotes || dragMode == DragMode::ResizeNote)
        dragChanged = true;

    if (dragMode == DragMode::Marquee)
    {
        marqueeEnd = pt;
        auto mr = juce::Rectangle<float>::leftTopRightBottom (
            std::min (marqueeStart.x, marqueeEnd.x), std::min (marqueeStart.y, marqueeEnd.y),
            std::max (marqueeStart.x, marqueeEnd.x), std::max (marqueeStart.y, marqueeEnd.y));
        selectedNoteIds.clear();
        if (const auto* tr = cachedModel.activeTrack())
        {
            for (const auto& n : tr->notes)
                if (noteRect (n).intersects (mr))
                    selectedNoteIds.push_back (n.id);
        }
        repaint();
        return;
    }

    double curBeat = xToBeat (pt.x);
    int curPitch = yToPitch (pt.y);
    double q = std::max (0.125, cachedModel.quantizeBeats);

    if (dragMode == DragMode::DrawNote || dragMode == DragMode::ResizeNote)
    {
        double rawEnd = std::max (dragOrigNoteStart + q, std::round (curBeat / q) * q);
        double newLen = std::clamp (rawEnd - dragOrigNoteStart, q, cachedModel.totalBeats() - dragOrigNoteStart);
        proc.modifyModel ([&] (tw::ProjectModel& m)
        {
            if (auto* tr = m.activeTrack())
                for (auto& n : tr->notes)
                    if (n.id == dragNoteId) { n.lengthBeats = newLen; break; }
        });
        syncFromProcessor();
    }
    else if (dragMode == DragMode::MoveNotes)
    {
        double dBeat = std::round ((curBeat - dragStartBeat) / q) * q;
        int dPitch = curPitch - dragStartPitch;
        double targetStart = std::clamp (dragOrigNoteStart + dBeat, 0.0, cachedModel.totalBeats() - dragOrigNoteLen);
        int targetPitch = std::clamp (dragOrigNotePitch + dPitch, MinMidi, MaxMidi);
        if (cachedModel.lockToKey) targetPitch = cachedModel.snapToScale (targetPitch);

        proc.modifyModel ([&] (tw::ProjectModel& m)
        {
            if (auto* tr = m.activeTrack())
            {
                for (auto& n : tr->notes)
                {
                    if (n.id == dragNoteId)
                    {
                        n.startBeat = targetStart;
                        n.pitch = targetPitch;
                        break;
                    }
                }
            }
        });
        syncFromProcessor();
    }
}

void PianoRollComponent::mouseUp (const juce::MouseEvent&)
{
    if (dragMode == DragMode::Erase)
    {
        if (eraseDidSomething && onModelEdited) onModelEdited();
    }
    else if ((dragMode == DragMode::MoveNotes || dragMode == DragMode::ResizeNote) && ! dragChanged)
    {
        if (! undoStack.empty()) undoStack.pop_back();   // just a click on a note: nothing to undo
    }
    else if (dragMode != DragMode::None && dragMode != DragMode::Marquee)
        if (onModelEdited) onModelEdited();
    dragChanged = false;
    dragMode = DragMode::None;
    dragNoteId = -1;
    repaint();
}

void PianoRollComponent::mouseDoubleClick (const juce::MouseEvent& e)
{
    if (! gridBounds().contains (e.position)) return;
    bool isEdge = false;
    int nid = hitTestNote (e.position, isEdge);
    if (nid >= 0)
    {
        pushUndo();
        proc.modifyModel ([&] (tw::ProjectModel& m) { m.removeNoteById (m.activeTrackIndex, nid); });
        selectedNoteIds.erase (std::remove (selectedNoteIds.begin(), selectedNoteIds.end(), nid), selectedNoteIds.end());
        syncFromProcessor();
        if (onModelEdited) onModelEdited();
    }
}

void PianoRollComponent::mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& wheel)
{
    scrollTopMidi += wheel.deltaY * 6.0f;
    clampScroll();
    repaint();
}

bool PianoRollComponent::isInterestedInDragSource (const SourceDetails& details)
{
    return details.description.toString().startsWith ("CHORD:");
}

void PianoRollComponent::itemDragMove (const SourceDetails& details)
{
    auto pt = details.localPosition.toFloat();
    int b = barAtX (pt.x);
    if (b != dropHighlightBar)
    {
        dropHighlightBar = b;
        repaint();
    }
}

void PianoRollComponent::itemDragExit (const SourceDetails&)
{
    dropHighlightBar = -1;
    repaint();
}

void PianoRollComponent::itemDropped (const SourceDetails& details)
{
    dropHighlightBar = -1;
    auto tokens = juce::StringArray::fromTokens (details.description.toString(), ":", "");
    if (tokens.size() == 3 && tokens[0] == "CHORD")
    {
        int root = tokens[1].getIntValue();
        auto qual = static_cast<tw::ChordQuality> (tokens[2].getIntValue());
        int bar = barAtX (details.localPosition.toFloat().x);
        tw::ChordSpec spec { root, qual };

        pushUndo();
        proc.modifyModel ([&] (tw::ProjectModel& m) { m.setChordAtBar (bar, spec, 0); });
        proc.auditionChord (spec);
        syncFromProcessor();
        if (onModelEdited) onModelEdited();
    }
    repaint();
}

void PianoRollComponent::showGridContextMenu (juce::Point<int> screenPos)
{
    juce::PopupMenu menu;
    menu.addItem (1, "Find Matching Chords");
    menu.addSeparator();
    menu.addItem (2, "Transpose +12 (Octave Up)");
    menu.addItem (3, "Transpose -12 (Octave Down)");
    menu.addItem (4, "Select All Notes");
    menu.addSeparator();
    menu.addItem (5, "Delete Selected   (Del)", ! selectedNoteIds.empty());
    menu.addSeparator();
    menu.addItem (6, "Undo", ! undoStack.empty());
    menu.addItem (7, "Redo", ! redoStack.empty());

    menu.showMenuAsync (juce::PopupMenu::Options().withTargetScreenArea ({ screenPos.x, screenPos.y, 1, 1 }),
                        [this] (int r)
    {
        if (r == 1 && onFindMatchingChords)
        {
            onFindMatchingChords (selectedNoteIds);
        }
        else if (r == 2 || r == 3)
        {
            int semi = (r == 2) ? 12 : -12;
            pushUndo();
            proc.modifyModel ([&] (tw::ProjectModel& m) { m.transposeNotes (m.activeTrackIndex, selectedNoteIds, semi); });
            syncFromProcessor();
            if (onModelEdited) onModelEdited();
        }
        else if (r == 4)
        {
            selectedNoteIds.clear();
            if (const auto* tr = cachedModel.activeTrack())
                for (const auto& n : tr->notes)
                    selectedNoteIds.push_back (n.id);
            repaint();
        }
        else if (r == 5 && ! selectedNoteIds.empty())
        {
            deleteSelected();
        }
        else if (r == 6) undo();
        else if (r == 7) redo();
    });
}

void PianoRollComponent::showChordContextMenu (int barIndex, juce::Point<int> screenPos)
{
    auto existing = cachedModel.chordAtBeat (barIndex * 4.0 + 0.01);
    juce::PopupMenu menu;
    menu.addItem (1, "Find Matching Chords");
    if (existing.has_value())
    {
        menu.addSeparator();
        menu.addItem (2, "Root Position", true, existing->inversion == 0);
        menu.addItem (3, "1st Inversion", true, existing->inversion == 1);
        menu.addItem (4, "2nd Inversion", true, existing->inversion == 2);
        menu.addSeparator();
        menu.addItem (5, "Remove Chord");
    }

    menu.showMenuAsync (juce::PopupMenu::Options().withTargetScreenArea ({ screenPos.x, screenPos.y, 1, 1 }),
                        [this, barIndex] (int r)
    {
        if (r == 1 && onFindMatchingChords)
            onFindMatchingChords ({});
        else if (r >= 2 && r <= 4)
        {
            int inv = r - 2;
            pushUndo();
            proc.modifyModel ([&] (tw::ProjectModel& m) { m.setChordInversionAtBar (barIndex, inv); });
            syncFromProcessor();
            if (auto ch = cachedModel.chordAtBeat (barIndex * 4.0 + 0.01))
                proc.auditionChord (ch->chord, ch->inversion);
            if (onModelEdited) onModelEdited();
        }
        else if (r == 5)
        {
            pushUndo();
            proc.modifyModel ([&] (tw::ProjectModel& m) { m.removeChordAtBar (barIndex); });
            syncFromProcessor();
            if (onModelEdited) onModelEdited();
        }
    });
}
