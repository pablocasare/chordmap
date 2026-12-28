#include "PluginEditor.h"
#include <algorithm>
#include <cmath>

namespace
{
juce::String friendlyScale (tw::ScaleType s)
{
    switch (s)
    {
        case tw::ScaleType::Major:        return "major";
        case tw::ScaleType::NaturalMinor: return "minor";
        default:                          return juce::String (tw::scaleName (s));
    }
}

juce::String keyLabel (const tw::ProjectModel& m)
{
    return juce::String (tw::pitchClassName (m.keyRoot)) + " " + friendlyScale (m.scaleType);
}
}

// =========================================================================
// PillButton
// =========================================================================
void PillButton::drawIcon (juce::Graphics& g, Icon icon, juce::Rectangle<float> r, juce::Colour c)
{
    g.setColour (c);
    const auto cx = r.getCentreX(), cy = r.getCentreY();
    const float s = std::min (r.getWidth(), r.getHeight());
    juce::Path p;
    switch (icon)
    {
        case Icon::Play:
            p.addTriangle (cx - s * 0.22f, cy - s * 0.28f, cx - s * 0.22f, cy + s * 0.28f, cx + s * 0.30f, cy);
            g.fillPath (p);
            break;
        case Icon::Stop:
            g.fillRoundedRectangle (cx - s * 0.22f, cy - s * 0.22f, s * 0.44f, s * 0.44f, 2.0f);
            break;
        case Icon::Undo:
        case Icon::Redo:
        {
            const float rad = s * 0.26f;
            const bool undo = icon == Icon::Undo;
            p.addCentredArc (cx, cy + s * 0.04f, rad, rad, 0.0f,
                             undo ? -juce::MathConstants<float>::pi * 0.55f : juce::MathConstants<float>::pi * 0.55f,
                             undo ? juce::MathConstants<float>::pi * 0.75f : -juce::MathConstants<float>::pi * 0.75f, true);
            g.strokePath (p, juce::PathStrokeType (1.8f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            const float ax = undo ? cx - rad * 0.95f : cx + rad * 0.95f, ay = cy - rad * 0.45f;
            juce::Path a;
            const float d = undo ? -1.0f : 1.0f;
            a.addTriangle (ax - 4.0f * d, ay - 1.5f, ax + 3.0f * d, ay - 4.5f, ax + 2.0f * d, ay + 3.5f);
            g.fillPath (a);
            break;
        }
        case Icon::Gear:
        {
            const float ro = s * 0.32f, ri = s * 0.22f;
            for (int k = 0; k < 8; ++k)
            {
                const float a = k * juce::MathConstants<float>::twoPi / 8.0f;
                juce::Path t;
                t.addRoundedRectangle (-2.2f, -ro - 1.0f, 4.4f, 5.0f, 1.0f);
                t.applyTransform (juce::AffineTransform::rotation (a).translated (cx, cy));
                g.fillPath (t);
            }
            g.drawEllipse (cx - ri, cy - ri, ri * 2, ri * 2, 2.6f);
            break;
        }
        case Icon::Close:
            g.drawLine (cx - s * 0.2f, cy - s * 0.2f, cx + s * 0.2f, cy + s * 0.2f, 1.7f);
            g.drawLine (cx + s * 0.2f, cy - s * 0.2f, cx - s * 0.2f, cy + s * 0.2f, 1.7f);
            break;
        case Icon::Left:
        case Icon::Right:
        {
            const float d = icon == Icon::Left ? 1.0f : -1.0f;
            p.startNewSubPath (cx + s * 0.1f * d, cy - s * 0.2f);
            p.lineTo (cx - s * 0.1f * d, cy);
            p.lineTo (cx + s * 0.1f * d, cy + s * 0.2f);
            g.strokePath (p, juce::PathStrokeType (1.8f, juce::PathStrokeType::mitered, juce::PathStrokeType::rounded));
            break;
        }
        case Icon::Dice:
        {
            auto b = juce::Rectangle<float> (s * 0.52f, s * 0.52f).withCentre ({ cx, cy });
            g.drawRoundedRectangle (b, 2.5f, 1.4f);
            const float d = b.getWidth() * 0.26f, rr = 1.6f;
            g.fillEllipse (cx - rr, cy - rr, rr * 2, rr * 2);
            g.fillEllipse (cx - d - rr, cy - d - rr, rr * 2, rr * 2);
            g.fillEllipse (cx + d - rr, cy + d - rr, rr * 2, rr * 2);
            break;
        }
        case Icon::Spark:
        {
            const float a = s * 0.30f, b = s * 0.08f;
            p.startNewSubPath (cx, cy - a);
            p.quadraticTo (cx + b, cy - b, cx + a, cy);
            p.quadraticTo (cx + b, cy + b, cx, cy + a);
            p.quadraticTo (cx - b, cy + b, cx - a, cy);
            p.quadraticTo (cx - b, cy - b, cx, cy - a);
            g.fillPath (p);
            break;
        }
        default: break;
    }
}

void PillButton::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced (0.5f);
    const bool hov = isMouseOver() && isEnabled();
    const float rad = round ? r.getHeight() * 0.5f : 6.0f;

    juce::Colour fill, text, edge;
    if (accent)       { fill = twui::col::ivory.withMultipliedBrightness (hov ? 1.04f : 0.96f); text = twui::col::onAccent; edge = fill; }
    else if (toggled) { fill = twui::col::cardHover; text = twui::col::ink; edge = twui::col::teal.withAlpha (0.55f); }
    else              { fill = hov ? twui::col::cardHover : twui::col::card; text = hov ? twui::col::ink : twui::col::sub; edge = twui::col::border; }
    if (! isEnabled()) text = text.withAlpha (0.35f);
    if (down) fill = fill.darker (0.12f);

    g.setColour (fill);
    g.fillRoundedRectangle (r, rad);
    g.setColour (edge);
    g.drawRoundedRectangle (r, rad, 1.0f);
    if (toggled && ! accent && ! round)
    {
        g.setColour (twui::col::teal);
        g.fillRoundedRectangle (r.getX() + 8.0f, r.getBottom() - 3.0f, r.getWidth() - 16.0f, 1.5f, 0.75f);
    }

    auto content = r.reduced (10.0f, 0.0f);
    if (dropdown)
    {
        auto ar = content.removeFromRight (8.0f);
        juce::Path a;
        a.startNewSubPath (ar.getX(), ar.getCentreY() - 1.5f);
        a.lineTo (ar.getCentreX(), ar.getCentreY() + 2.0f);
        a.lineTo (ar.getRight(), ar.getCentreY() - 1.5f);
        g.setColour (text.withAlpha (0.7f));
        g.strokePath (a, juce::PathStrokeType (1.3f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        content.removeFromRight (6.0f);
    }

    if (icon != Icon::None && label.isEmpty())
    {
        drawIcon (g, icon, r.reduced (r.getWidth() * 0.12f), text);
        return;
    }
    if (icon != Icon::None)
    {
        drawIcon (g, icon, content.removeFromLeft (14.0f), text);
        content.removeFromLeft (6.0f);
    }
    g.setColour (text);
    g.setFont (accent ? fonts.bld (12.5f) : fonts.med (12.5f));
    g.drawText (label, content, icon != Icon::None || dropdown ? juce::Justification::centredLeft : juce::Justification::centred, true);
}

// =========================================================================
// MidiDragTile
// =========================================================================
MidiDragTile::MidiDragTile (ChordMapProcessor& processor, const twui::Fonts& f)
    : proc (processor), fonts (f)
{
    setMouseCursor (juce::MouseCursor::DraggingHandCursor);
}

void MidiDragTile::setTrack (int idx, const juce::String& title, juce::Colour accent)
{
    trackIndex = idx; label = title; accentCol = accent;
    repaint();
}

void MidiDragTile::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced (0.5f);
    const bool hov = isMouseOver();
    g.setColour (hov ? twui::col::cardHover : twui::col::card);
    g.fillRoundedRectangle (r, 10.0f);
    g.setColour (hov ? accentCol : twui::col::border);
    g.drawRoundedRectangle (r, 10.0f, 1.0f);

    // note preview on the left
    auto snap = proc.getModelSnapshot();
    auto pv = juce::Rectangle<float> (r.getX() + 10.0f, r.getY() + 9.0f, 46.0f, r.getHeight() - 18.0f);
    g.setColour (twui::col::bgDeep);
    g.fillRoundedRectangle (pv, 6.0f);
    const double totalB = std::max (4.0, snap.totalBeats());
    auto drawNotes = [&] (const std::vector<tw::MidiNote>& ns, juce::Colour c)
    {
        if (ns.empty()) return;
        int lo = 127, hi = 0;
        for (const auto& n : ns) { lo = std::min (lo, n.pitch); hi = std::max (hi, n.pitch); }
        g.setColour (c);
        auto in = pv.reduced (5.0f, 6.0f);
        for (const auto& n : ns)
        {
            const float nx = in.getX() + (float) (n.startBeat / totalB) * in.getWidth();
            const float nw = std::max (1.5f, (float) (n.lengthBeats / totalB) * in.getWidth());
            const float ny = in.getY() + (hi > lo ? (in.getHeight() - 2.0f) * (float) (hi - n.pitch) / (float) (hi - lo) : in.getHeight() * 0.5f);
            g.fillRect (nx, ny, nw, 2.0f);
        }
    };
    bool any = false;
    if (trackIndex >= 0 && trackIndex < (int) snap.tracks.size())
    {
        drawNotes (snap.tracks[(size_t) trackIndex].notes, accentCol);
        any = ! snap.tracks[(size_t) trackIndex].notes.empty();
    }
    else
        for (const auto& t : snap.tracks) { drawNotes (t.notes, juce::Colour (t.colourARGB)); any = any || ! t.notes.empty(); }

    auto tr = r.withTrimmedLeft (66.0f);
    g.setColour (any ? twui::col::ink : twui::col::dim);
    g.setFont (fonts.bld (13.0f));
    g.drawText (label, tr.withTrimmedBottom (r.getHeight() * 0.45f).withTrimmedTop (4.0f), juce::Justification::bottomLeft, true);
    g.setColour (twui::col::sub);
    g.setFont (fonts.med (11.0f));
    g.drawText (any ? "Drag into FL" : "Nothing to drag yet", tr.withTrimmedTop (r.getHeight() * 0.55f).withTrimmedBottom (4.0f),
                juce::Justification::topLeft, true);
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
// TrackTabs
// =========================================================================
TrackTabs::TrackTabs (ChordMapProcessor& processor, const twui::Fonts& f) : proc (processor), fonts (f)
{
    syncFromProcessor();
}

void TrackTabs::syncFromProcessor()
{
    snap = proc.getModelSnapshot();
    layoutTabs();
    repaint();
}

void TrackTabs::layoutTabs()
{
    tabRects.clear();
    int x = 0;
    for (const auto& t : snap.tracks)
    {
        const int w = 46 + (int) juce::GlyphArrangement::getStringWidth (fonts.bld (13.0f), juce::String (t.name));
        tabRects.push_back ({ x, 7, w, getHeight() - 14 });
        x += w + 6;
    }
    addRect = { x, 7, 32, getHeight() - 14 };
}

int TrackTabs::preferredWidth() const { return addRect.getRight() + 2; }

juce::Rectangle<int> TrackTabs::dotRect (int i) const
{
    auto r = tabRects[(size_t) i];
    return { r.getX() + 10, r.getCentreY() - 7, 14, 14 };
}

void TrackTabs::paint (juce::Graphics& g)
{
    for (int i = 0; i < (int) tabRects.size(); ++i)
    {
        const auto& t = snap.tracks[(size_t) i];
        auto r = tabRects[(size_t) i].toFloat();
        const bool active = i == snap.activeTrackIndex;
        const bool hov = i == hover;
        const bool audible = snap.isTrackAudible (i);
        const juce::Colour c (t.colourARGB);

        g.setColour (active ? twui::col::card : (hov ? twui::col::panelAlt : twui::col::bg));
        g.fillRoundedRectangle (r, 6.0f);
        g.setColour (active ? twui::col::borderHi : twui::col::border.withAlpha (hov ? 1.0f : 0.0f));
        g.drawRoundedRectangle (r.reduced (0.5f), 6.0f, 1.0f);
        if (active)
        {
            g.setColour (c);
            g.fillRoundedRectangle (r.getX() + 10.0f, r.getBottom() - 2.5f, r.getWidth() - 20.0f, 2.0f, 1.0f);
        }

        auto d = dotRect (i).toFloat().reduced (3.5f);
        if (audible) { g.setColour (c); g.fillEllipse (d); }
        else         { g.setColour (c.withAlpha (0.6f)); g.drawEllipse (d, 1.4f); }
        if (t.solo)
        {
            g.setColour (twui::col::onAccent);
            g.setFont (fonts.bld (8.0f));
            g.drawText ("S", d, juce::Justification::centred);
        }

        g.setColour (active ? twui::col::ink : (audible ? twui::col::sub : twui::col::dim));
        g.setFont (fonts.med (13.0f));
        g.drawText (juce::String (t.name), r.withTrimmedLeft (30.0f).withTrimmedRight (12.0f), juce::Justification::centredLeft, true);
    }

    auto a = addRect.toFloat();
    g.setColour (hover == -1 ? twui::col::panelAlt : twui::col::bg);
    g.fillRoundedRectangle (a, 6.0f);
    g.setColour (twui::col::border);
    g.drawRoundedRectangle (a.reduced (0.5f), 6.0f, 1.0f);
    g.setColour (twui::col::sub);
    g.drawLine (a.getCentreX() - 5, a.getCentreY(), a.getCentreX() + 5, a.getCentreY(), 1.6f);
    g.drawLine (a.getCentreX(), a.getCentreY() - 5, a.getCentreX(), a.getCentreY() + 5, 1.6f);
}

void TrackTabs::mouseMove (const juce::MouseEvent& e)
{
    int h = -2;
    for (int i = 0; i < (int) tabRects.size(); ++i) if (tabRects[(size_t) i].contains (e.getPosition())) h = i;
    if (addRect.contains (e.getPosition())) h = -1;
    if (h != hover) { hover = h; repaint(); }
    setMouseCursor (h == -2 ? juce::MouseCursor::NormalCursor : juce::MouseCursor::PointingHandCursor);
}

void TrackTabs::mouseDown (const juce::MouseEvent& e)
{
    auto pt = e.getPosition();
    if (addRect.contains (pt)) { showAddMenu (e.getScreenPosition()); return; }
    for (int i = 0; i < (int) tabRects.size(); ++i)
    {
        if (! tabRects[(size_t) i].contains (pt)) continue;
        if (e.mods.isPopupMenu()) { showTrackMenu (i, e.getScreenPosition()); return; }
        if (dotRect (i).expanded (3).contains (pt))
        {
            // the dot is the mute switch
            proc.modifyModel ([i] (tw::ProjectModel& m) { m.tracks[(size_t) i].muted = ! m.tracks[(size_t) i].muted; });
            syncFromProcessor();
            if (onTracksChanged) onTracksChanged();
            return;
        }
        proc.modifyModel ([i] (tw::ProjectModel& m) { m.activeTrackIndex = i; });
        syncFromProcessor();
        if (onTrackSelectionChanged) onTrackSelectionChanged();
        return;
    }
}

void TrackTabs::showTrackMenu (int i, juce::Point<int> screenPos)
{
    const auto& t = snap.tracks[(size_t) i];
    juce::PopupMenu sound;
    for (int p = 0; p < (int) tw::VoicePreset::Count; ++p)
        sound.addItem (100 + p, tw::voicePresetName ((tw::VoicePreset) p), true, (int) t.preset == p);

    juce::PopupMenu m;
    m.addSectionHeader (juce::String (t.name));
    m.addItem (1, "Mute", true, t.muted);
    m.addItem (2, "Solo", true, t.solo);
    m.addSubMenu ("Sound", sound);
    m.addSeparator();
    m.addItem (3, t.isChordTrack ? "Clear chords" : "Clear notes", ! t.notes.empty() || (t.isChordTrack && ! snap.progression.empty()));
    m.addItem (4, "Delete track", ! t.isChordTrack && snap.tracks.size() > 1);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetScreenArea ({ screenPos.x, screenPos.y, 1, 1 }), [this, i] (int r)
    {
        if (r == 0) return;
        if (r >= 3 && onBeforeEdit) onBeforeEdit();
        proc.modifyModel ([i, r] (tw::ProjectModel& m)
        {
            if (i >= (int) m.tracks.size()) return;
            auto& tr = m.tracks[(size_t) i];
            if (r == 1) tr.muted = ! tr.muted;
            else if (r == 2) tr.solo = ! tr.solo;
            else if (r == 3) { if (tr.isChordTrack) { m.progression.clear(); m.rebuildChordsTrack(); } else tr.notes.clear(); }
            else if (r == 4)
            {
                m.tracks.erase (m.tracks.begin() + i);
                if (m.activeTrackIndex >= i) m.activeTrackIndex = std::max (0, m.activeTrackIndex - 1);
            }
            else if (r >= 100) tr.preset = (tw::VoicePreset) (r - 100);
        });
        syncFromProcessor();
        if (onTracksChanged) onTracksChanged();
    });
}

void TrackTabs::showAddMenu (juce::Point<int> screenPos)
{
    juce::PopupMenu m;
    m.addSectionHeader ("Add a track");
    m.addItem (1, "Lead");
    m.addItem (2, "Pluck");
    m.addItem (3, "Keys");
    m.addItem (4, "Sub bass");
    m.addItem (5, "Chords", snap.chordTrackIndex() < 0);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetScreenArea ({ screenPos.x, screenPos.y, 1, 1 }), [this] (int r)
    {
        if (r == 0) return;
        if (onBeforeEdit) onBeforeEdit();
        proc.modifyModel ([r] (tw::ProjectModel& m)
        {
            if (m.tracks.size() >= 8) return;
            static const char* names[] = { "", "Lead", "Pluck", "Keys", "Sub", "Chords" };
            static const uint32_t cols[] = { 0, 0xffe58fa8, 0xff8fc9b0, 0xffe0b36a, 0xff9a8fd6, 0xff7fd8be };
            static const tw::VoicePreset presets[] = { tw::VoicePreset::SmoothLead, tw::VoicePreset::SmoothLead, tw::VoicePreset::Pluck,
                                                       tw::VoicePreset::WarmEPiano, tw::VoicePreset::WarmSubBass, tw::VoicePreset::WarmEPiano };
            m.activeTrackIndex = m.addTrack (names[r], cols[r], presets[r], r == 5);
            if (r == 5) m.rebuildChordsTrack();
        });
        syncFromProcessor();
        if (onTracksChanged) onTracksChanged();
    });
}

// =========================================================================
// SuggestPanel
// =========================================================================
SuggestPanel::SuggestPanel (ChordMapProcessor& processor, const twui::Fonts& f)
    : proc (processor), fonts (f),
      prevBtn (f, {}, PillButton::Icon::Left), nextBtn (f, {}, PillButton::Icon::Right),
      closeBtn (f, {}, PillButton::Icon::Close), inKeyBtn (f, "In key only")
{
    for (auto* b : { &prevBtn, &nextBtn, &closeBtn, &inKeyBtn }) addAndMakeVisible (b);
    prevBtn.setRound (true); nextBtn.setRound (true); closeBtn.setRound (true); inKeyBtn.setRound (true);
    inKeyBtn.setToggled (true);
    prevBtn.onClick = [this] { setBar ((bar + numBars - 1) % numBars); };
    nextBtn.onClick = [this] { setBar ((bar + 1) % numBars); };
    closeBtn.onClick = [this] { if (onClose) onClose(); };
    inKeyBtn.onClick = [this] { inKeyOnly = ! inKeyOnly; inKeyBtn.setToggled (inKeyOnly); refresh(); };
}

void SuggestPanel::setBar (int b)
{
    bar = juce::jlimit (0, std::max (0, numBars - 1), b);
    refresh();
}

void SuggestPanel::refresh()
{
    auto m = proc.getModelSnapshot();
    numBars = m.numBars;
    bar = juce::jlimit (0, numBars - 1, bar);
    rows.clear();

    // notes of every non-chord track that sound in this bar, weighted by how long they sound
    std::vector<tw::WeightedPitch> notes;
    const double b0 = bar * 4.0, b1 = b0 + 4.0;
    for (int ti = 0; ti < (int) m.tracks.size(); ++ti)
    {
        const auto& t = m.tracks[(size_t) ti];
        if (t.isChordTrack) continue;
        for (const auto& n : t.notes)
        {
            const double ov = std::min (b1, n.startBeat + n.lengthBeats) - std::max (b0, n.startBeat);
            if (ov > 1e-6) notes.push_back ({ n.pitch, t.preset == tw::VoicePreset::WarmSubBass ? ov * 1.5 : ov });
        }
    }
    basedOnNotes = ! notes.empty();

    auto addRow = [&] (const tw::ChordSpec& c, float fit, bool inKey)
    {
        for (const auto& r : rows) if (r.chord == c) return;
        if ((int) rows.size() < 8) rows.push_back ({ c, fit, inKey });
    };

    if (basedOnNotes)
    {
        for (const auto& mt : tw::findMatchingChords (notes, m.keyRoot, m.scaleType))
        {
            const bool inKey = mt.diatonicFit >= 0.999f;
            if (inKeyOnly && ! inKey) continue;
            addRow (mt.chord, mt.fitScore, inKey);
            if (rows.size() >= 8) break;
        }
    }
    else
    {
        // nothing written in this bar yet: the chords of the key, most useful first
        const int order[] = { 0, 5, 3, 6, 2, 4, 1 };
        for (int d : order) addRow (m.diatonicChord (d, true), 0.0f, true);
        addRow (m.diatonicChord (0, false), 0.0f, true);
    }
    repaint();
}

int SuggestPanel::ideasTop() const { return getHeight() - 196; }
int SuggestPanel::visibleRows() const { return juce::jlimit (0, (int) rows.size(), (ideasTop() - 104 - 6) / 44); }
juce::Rectangle<int> SuggestPanel::surpriseRect() const { return { 14, ideasTop() + 36 + 2 * 40, getWidth() - 28, 34 }; }

juce::Rectangle<int> SuggestPanel::rowRect (int i) const { return { 14, 104 + i * 44, getWidth() - 28, 38 }; }
juce::Rectangle<int> SuggestPanel::useRect (int i) const { auto r = rowRect (i); return { r.getRight() - 52, r.getY() + 7, 44, r.getHeight() - 14 }; }
juce::Rectangle<int> SuggestPanel::ideaRect (int i) const
{
    const int w = (getWidth() - 28 - 8) / 3;
    return { 14 + (i % 3) * (w + 4), ideasTop() + 36 + (i / 3) * 40, w, 34 };
}

void SuggestPanel::resized()
{
    closeBtn.setBounds (getWidth() - 40, 14, 28, 28);
    prevBtn.setBounds (getWidth() - 106, 14, 28, 28);
    nextBtn.setBounds (getWidth() - 74, 14, 28, 28);
    inKeyBtn.setBounds (14, 66, 96, 26);
}

void SuggestPanel::paint (juce::Graphics& g)
{
    g.fillAll (twui::col::panel);
    g.setColour (twui::col::border);
    g.drawVerticalLine (0, 0.0f, (float) getHeight());

    auto m = proc.getModelSnapshot();
    g.setColour (twui::col::ink);
    g.setFont (fonts.bld (16.0f));
    g.drawText ("Bar " + juce::String (bar + 1), 14, 12, 120, 20, juce::Justification::centredLeft);
    g.setColour (twui::col::sub);
    g.setFont (fonts.med (11.5f));
    g.drawText (basedOnNotes ? "Chords that fit your notes here" : "Chords in " + keyLabel (m), 14, 32, getWidth() - 130, 16,
                juce::Justification::centredLeft, true);
    g.setColour (twui::col::dim);
    g.drawText ("Click to hear", inKeyBtn.getRight() + 10, 66, getWidth() - inKeyBtn.getRight() - 24, 26, juce::Justification::centredRight);

    const auto current = m.chordAtBeat (bar * 4.0 + 0.01);
    float fitHi = 0.0f, fitLo = 1.0f;
    for (const auto& rw : rows) { fitHi = std::max (fitHi, rw.fit); fitLo = std::min (fitLo, rw.fit); }
    for (int i = 0; i < visibleRows(); ++i)
    {
        const auto& row = rows[(size_t) i];
        auto r = rowRect (i).toFloat();
        const bool hov = i == hoverRow;
        const bool isCurrent = current.has_value() && current->chord == row.chord;
        const auto c = twui::col::forCategory (tw::chordCategory (row.chord.quality));

        g.setColour (hov ? twui::col::cardHover : twui::col::card);
        g.fillRoundedRectangle (r, 6.0f);
        g.setColour (isCurrent ? c.withAlpha (0.8f) : twui::col::border);
        g.drawRoundedRectangle (r.reduced (0.5f), 6.0f, 1.0f);
        g.setColour (c);
        g.fillRoundedRectangle (r.getX() + 8.0f, r.getY() + 10.0f, 3.0f, r.getHeight() - 20.0f, 1.5f);

        g.setColour (twui::col::ink);
        g.setFont (fonts.bld (14.0f));
        g.drawText (tw::chordDisplayName (row.chord), r.withTrimmedLeft (20.0f).withWidth (90.0f), juce::Justification::centredLeft, true);

        if (basedOnNotes)
        {
            auto bar = juce::Rectangle<float> (r.getX() + 112.0f, r.getCentreY() - 2.0f, r.getWidth() - 112.0f - 64.0f, 4.0f);
            g.setColour (twui::col::bgDeep);
            g.fillRoundedRectangle (bar, 2.0f);
            g.setColour (c.withAlpha (0.9f));
                        const float rel = fitHi - fitLo > 1e-4f ? (row.fit - fitLo) / (fitHi - fitLo) : 1.0f;   // best match = full bar
            g.fillRoundedRectangle (bar.withWidth (bar.getWidth() * (0.25f + 0.75f * rel)), 2.0f);
        }
        else if (i < 7)
        {
            static const char* roman[] = { "i", "VI", "iv", "VII", "III", "v", "ii" };
            g.setColour (twui::col::sub);
            g.setFont (fonts.mon (12.0f));
            g.drawText (roman[i], r.withTrimmedLeft (112.0f).withTrimmedRight (64.0f), juce::Justification::centredLeft);
        }

        auto u = useRect (i).toFloat();
        g.setColour (hov ? twui::col::ivory : twui::col::panelAlt);
        g.fillRoundedRectangle (u, 5.0f);
        g.setColour (hov ? twui::col::onAccent : twui::col::sub);
        g.setFont (fonts.bld (11.5f));
        g.drawText ("Use", u, juce::Justification::centred);
    }
    if (rows.empty())
    {
        g.setColour (twui::col::sub);
        g.setFont (fonts.med (12.0f));
        g.drawText ("Nothing in key fits these notes. Turn off In key only.", rowRect (0), juce::Justification::centred, true);
    }

    // starter progressions
    const int it = ideasTop();
    g.setColour (twui::col::border);
    g.drawHorizontalLine (it, 14.0f, (float) getWidth() - 14.0f);
    g.setColour (twui::col::ink);
    g.setFont (fonts.bld (13.0f));
    g.drawText ("Start from an idea", 14, it + 10, 200, 18, juce::Justification::centredLeft);
    g.setColour (twui::col::dim);
    g.setFont (fonts.med (11.0f));
    g.drawText ("fills every bar", getWidth() - 120, it + 10, 106, 18, juce::Justification::centredRight);
    for (int i = 0; i < tw::numProgressionIdeas() && i < 6; ++i)
    {
        auto r = ideaRect (i).toFloat();
        const bool hov = i == hoverIdea;
        g.setColour (hov ? twui::col::cardHover : twui::col::card);
        g.fillRoundedRectangle (r, 6.0f);
        g.setColour (hov ? twui::col::teal.withAlpha (0.6f) : twui::col::border);
        g.drawRoundedRectangle (r.reduced (0.5f), 6.0f, 1.0f);
        g.setColour (hov ? twui::col::ink : twui::col::sub);
        g.setFont (fonts.med (12.5f));
        g.drawText (tw::progressionIdeaName (i), r, juce::Justification::centred);
    }
    {
        auto r = surpriseRect().toFloat();
        g.setColour (hoverSurprise ? twui::col::cardHover : twui::col::card);
        g.fillRoundedRectangle (r, 6.0f);
        g.setColour (hoverSurprise ? twui::col::teal.withAlpha (0.6f) : twui::col::border);
        g.drawRoundedRectangle (r.reduced (0.5f), 6.0f, 1.0f);
        auto ic = r.withWidth (22.0f).translated (r.getWidth() * 0.5f - 70.0f, 0.0f);
        PillButton::drawIcon (g, PillButton::Icon::Dice, ic, hoverSurprise ? twui::col::teal : twui::col::sub);
        g.setColour (hoverSurprise ? twui::col::ink : twui::col::sub);
        g.setFont (fonts.med (12.5f));
        g.drawText ("Surprise me  (new each click)", r.withTrimmedLeft (r.getWidth() * 0.5f - 44.0f), juce::Justification::centredLeft);
    }
}

void SuggestPanel::mouseMove (const juce::MouseEvent& e)
{
    int hr = -1, hi = -1;
    for (int i = 0; i < visibleRows(); ++i) if (rowRect (i).contains (e.getPosition())) hr = i;
    for (int i = 0; i < std::min (6, tw::numProgressionIdeas()); ++i) if (ideaRect (i).contains (e.getPosition())) hi = i;
    const bool hs = surpriseRect().contains (e.getPosition());
    if (hr != hoverRow || hi != hoverIdea || hs != hoverSurprise) { hoverRow = hr; hoverIdea = hi; hoverSurprise = hs; repaint(); }
    setMouseCursor (hr >= 0 || hi >= 0 || hs ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
}

void SuggestPanel::mouseDown (const juce::MouseEvent& e)
{
    dragStarted = false;
    pressedRow = -1;
    for (int i = 0; i < std::min (6, tw::numProgressionIdeas()); ++i)
        if (ideaRect (i).contains (e.getPosition())) { if (onUseIdea) onUseIdea (i); return; }
    if (surpriseRect().contains (e.getPosition())) { if (onSurprise) onSurprise(); return; }
    for (int i = 0; i < visibleRows(); ++i)
    {
        if (! rowRect (i).contains (e.getPosition())) continue;
        if (useRect (i).contains (e.getPosition()))
        {
            if (onUseChord) onUseChord (bar, rows[(size_t) i].chord);
            return;
        }
        pressedRow = i;
        proc.auditionChord (rows[(size_t) i].chord);
        return;
    }
}

void SuggestPanel::mouseDrag (const juce::MouseEvent& e)
{
    if (dragStarted || pressedRow < 0 || e.getDistanceFromDragStart() < 8) return;
    if (auto* ddc = juce::DragAndDropContainer::findParentDragContainerFor (this))
    {
        dragStarted = true;
        const auto& ch = rows[(size_t) pressedRow].chord;
        ddc->startDragging ("CHORD:" + juce::String (ch.root) + ":" + juce::String ((int) ch.quality), this);
    }
}

// =========================================================================
// ChordMapEditor
// =========================================================================
ChordMapEditor::ChordMapEditor (ChordMapProcessor& p)
    : AudioProcessorEditor (&p),
      proc (p),
      playBtn (fonts, {}, PillButton::Icon::Play),
      keyBtn (fonts, "A minor"),
      bars4Btn (fonts, "4 bars"), bars8Btn (fonts, "8 bars"),
      suggestBtn (fonts, "Suggest chords", PillButton::Icon::Spark),
      undoBtn (fonts, {}, PillButton::Icon::Undo), redoBtn (fonts, {}, PillButton::Icon::Redo),
      gearBtn (fonts, {}, PillButton::Icon::Gear),
      lockBtn (fonts, "Lock to key"),
      swingBtn (fonts, "Straight"), voicingBtn (fonts, "Close"), colorBtn (fonts, "Color"),
      hookBtn (fonts, "Write a hook", PillButton::Icon::Spark), newTakeBtn (fonts, "New take", PillButton::Icon::Dice),
      followBtn (fonts, "Follow chords"),
      tabs (p, fonts), pianoRoll (p, fonts), suggest (p, fonts),
      trackTile (p, fonts), allTile (p, fonts)
{
    setLookAndFeel (&lnf);
    setSize (1180, 720);
    setResizable (true, true);
    setResizeLimits (960, 600, 1920, 1200);
    setWantsKeyboardFocus (true);

    playBtn.setRound (true);
    playBtn.setAccent (true);
    keyBtn.setDropdown (true);
    swingBtn.setDropdown (true);
    voicingBtn.setDropdown (true);
    colorBtn.setDropdown (true);
    hookBtn.setDropdown (true);
    hookBtn.setAccent (true);
    for (auto* b : { &undoBtn, &redoBtn, &gearBtn }) b->setRound (true);
    for (auto* b : { &swingBtn, &voicingBtn, &colorBtn, &hookBtn, &newTakeBtn, &followBtn }) addChildComponent (b);
    swingBtn.setVisible (true);
    swingBtn.onClick = [this] { showSwingMenu(); };
    voicingBtn.onClick = [this] { showVoicingMenu(); };
    colorBtn.onClick = [this] { showColorMenu(); };
    hookBtn.onClick = [this] { showHookMenu(); };
    newTakeBtn.onClick = [this] { writeHook (hookStyle, true); };
    followBtn.onClick = [this]
    {
        pianoRoll.pushUndo();
        proc.modifyModel ([] (tw::ProjectModel& m)
        {
            m.bassFollow = ! m.bassFollow;
            if (m.bassFollow) m.generateBass ((tw::BassStyle) std::max (0, m.bassStyle));
        });
        refreshAll();
    };

    for (auto* c : std::initializer_list<juce::Component*> { &playBtn, &keyBtn, &bars4Btn, &bars8Btn, &suggestBtn, &undoBtn, &redoBtn,
                                                             &gearBtn, &lockBtn, &tabs, &pianoRoll, &trackTile, &allTile })
        addAndMakeVisible (c);
    addChildComponent (suggest);

    playBtn.onClick = [this]
    {
        const bool next = ! proc.isPlayingNow();
        if (! next) proc.rewindTransport();   // stop goes back to bar 1, like FL
        proc.setInternalPlaying (next);
        playBtn.setIcon (next ? PillButton::Icon::Stop : PillButton::Icon::Play);
    };

    bpmSlider.setSliderStyle (juce::Slider::LinearBar);
    bpmSlider.setRange (60.0, 200.0, 1.0);
    bpmSlider.setTextValueSuffix (" BPM");
    bpmSlider.setColour (juce::Slider::textBoxTextColourId, twui::col::ink);
    bpmSlider.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    bpmSlider.setVelocityBasedMode (true);
    bpmSlider.onValueChange = [this]
    {
        const double v = bpmSlider.getValue();
        proc.modifyModel ([v] (tw::ProjectModel& m) { m.bpm = v; m.syncToHost = false; });   // typing a tempo = use your own tempo
    };
    addAndMakeVisible (bpmSlider);

    keyBtn.onClick = [this] { showKeyMenu(); };
    auto setBars = [this] (int b)
    {
        pianoRoll.pushUndo();
        proc.modifyModel ([b] (tw::ProjectModel& m) { m.setNumBars (b); m.rebuildChordsTrack(); });
        refreshAll();
    };
    bars4Btn.onClick = [setBars] { setBars (4); };
    bars8Btn.onClick = [setBars] { setBars (8); };
    suggestBtn.onClick = [this] { setSuggestVisible (! suggestOpen); };
    undoBtn.onClick = [this] { pianoRoll.undo(); refreshAll(); };
    redoBtn.onClick = [this] { pianoRoll.redo(); refreshAll(); };
    gearBtn.onClick = [this] { showSettingsMenu(); };
    undoBtn.setTooltipText ("Undo");
    lockBtn.onClick = [this]
    {
        proc.modifyModel ([] (tw::ProjectModel& m) { m.lockToKey = ! m.lockToKey; });
        refreshAll();
    };

    for (int s = 0; s < (int) tw::ChordStyle::Count; ++s)
    {
        auto* b = styleBtns.add (new PillButton (fonts, tw::chordStyleName ((tw::ChordStyle) s)));
        b->onClick = [this, s]
        {
            pianoRoll.pushUndo();
            proc.modifyModel ([s] (tw::ProjectModel& m) { m.chordStyle = (tw::ChordStyle) s; m.rebuildChordsTrack(); });
            if (auto snap = proc.getModelSnapshot(); ! snap.progression.empty())
                proc.setInternalPlaying (true), playBtn.setIcon (PillButton::Icon::Stop);
            refreshAll();
        };
        addChildComponent (b);
    }
    for (int s = 0; s < (int) tw::BassStyle::Count; ++s)
    {
        auto* b = bassBtns.add (new PillButton (fonts, tw::bassStyleName ((tw::BassStyle) s)));
        b->onClick = [this, s]
        {
            pianoRoll.pushUndo();
            proc.modifyModel ([s] (tw::ProjectModel& m) { m.generateBass ((tw::BassStyle) s); m.bassFollow = true; });
            refreshAll();
            pianoRoll.centerOnActiveTrack();
        };
        addChildComponent (b);
    }

    trackVol.setSliderStyle (juce::Slider::LinearHorizontal);
    trackVol.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    trackVol.setRange (0.0, 1.0, 0.01);
    trackVol.onValueChange = [this]
    {
        const float v = (float) trackVol.getValue();
        proc.modifyModel ([v] (tw::ProjectModel& m) { if (auto* t = m.activeTrack()) t->volume = v; });
    };
    addAndMakeVisible (trackVol);

    tabs.onBeforeEdit = [this] { pianoRoll.pushUndo(); };
    tabs.onTrackSelectionChanged = [this] { refreshAll(); pianoRoll.centerOnActiveTrack(); };
    tabs.onTracksChanged = [this] { refreshAll(); };

    pianoRoll.onModelEdited = [this] { refreshAll(); };
    pianoRoll.onFindMatchingChords = [this] (const std::vector<int>&) { setSuggestVisible (true); };
    pianoRoll.onEmptyChordSlotClicked = [this] (int bar) { setSuggestVisible (true, bar); };

    suggest.onClose = [this] { setSuggestVisible (false); };
    suggest.onUseChord = [this] (int bar, const tw::ChordSpec& ch)
    {
        pianoRoll.pushUndo();
        proc.modifyModel ([&] (tw::ProjectModel& m) { m.setChordAtBar (bar, ch, 0); });
        proc.auditionChord (ch);
        const int nb = proc.getModelSnapshot().numBars;
        suggest.setBar ((bar + 1) % nb);   // move on to the next bar
        refreshAll();
    };
    suggest.onSurprise = [this]
    {
        pianoRoll.pushUndo();
        const auto seed = (uint32_t) juce::Random::getSystemRandom().nextInt();
        proc.modifyModel ([seed] (tw::ProjectModel& m) { m.randomProgression (seed); });
        proc.setInternalPlaying (true);
        playBtn.setIcon (PillButton::Icon::Stop);
        refreshAll();
    };
    suggest.onUseIdea = [this] (int idea)
    {
        pianoRoll.pushUndo();
        proc.modifyModel ([idea] (tw::ProjectModel& m) { m.applyProgressionIdea (idea); });
        proc.setInternalPlaying (true);
        playBtn.setIcon (PillButton::Icon::Stop);
        refreshAll();
    };

    syncControls();
    resized();
    startTimerHz (30);
}

ChordMapEditor::~ChordMapEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void ChordMapEditor::setSuggestVisible (bool show, int bar)
{
    suggestOpen = show;
    if (show)
    {
        if (bar >= 0) suggest.setBar (bar);
        else
        {
            // aim at the first empty bar, else the bar under the playhead
            auto m = proc.getModelSnapshot();
            int target = (int) (proc.getPlayheadBeat() / 4.0) % std::max (1, m.numBars);
            for (int b = 0; b < m.numBars; ++b) if (! m.chordAtBeat (b * 4.0 + 0.01).has_value()) { target = b; break; }
            suggest.setBar (target);
        }
    }
    suggest.setVisible (show);
    suggestBtn.setToggled (show);
    suggestBtn.setAccent (false);
    resized();
}

void ChordMapEditor::setBubblePaletteVisible (bool show, const std::vector<int>&) { setSuggestVisible (show); }

void ChordMapEditor::refreshAll()
{
    syncControls();
    tabs.syncFromProcessor();
    pianoRoll.syncFromProcessor();
    if (suggest.isVisible()) suggest.refresh();
    trackTile.repaint();
    allTile.repaint();
    layoutTools();
    repaint();
}

void ChordMapEditor::syncControls()
{
    auto m = proc.getModelSnapshot();
    keyBtn.setText (keyLabel (m));
    bars4Btn.setToggled (m.numBars < 8);
    bars8Btn.setToggled (m.numBars >= 8);
    if (! bpmSlider.isMouseButtonDown())
        bpmSlider.setValue (m.syncToHost ? std::round (proc.getEffectiveBpm()) : m.bpm, juce::dontSendNotification);
    lockBtn.setToggled (m.lockToKey);
    swingBtn.setText (m.swing <= 0.501 ? juce::String ("Straight") : "Swing " + juce::String (juce::roundToInt (m.swing * 100)) + "%");
    swingBtn.setToggled (m.swing > 0.501);
    voicingBtn.setText (juce::String ("Voicing: ") + tw::voicingName (m.voicing));
    followBtn.setToggled (m.bassFollow);
    for (int s = 0; s < bassBtns.size(); ++s) bassBtns[s]->setToggled (m.bassStyle == s);
    for (int s = 0; s < styleBtns.size(); ++s) styleBtns[s]->setToggled ((int) m.chordStyle == s);
    undoBtn.setEnabled (true);

    if (const auto* t = m.activeTrack())
    {
        trackTile.setTrack (m.activeTrackIndex, juce::String (t->name), juce::Colour (t->colourARGB));
        trackVol.setValue (t->volume, juce::dontSendNotification);
    }
    allTile.setTrack (-1, "All tracks", twui::col::teal);
}

void ChordMapEditor::showKeyMenu()
{
    auto m = proc.getModelSnapshot();
    juce::PopupMenu roots, menu;
    for (int r = 0; r < 12; ++r) roots.addItem (1 + r, tw::pitchClassName (r), true, m.keyRoot == r);
    menu.addItem (200, "Detect key from my notes");
    menu.addSeparator();
    menu.addSectionHeader ("Key");
    for (int r = 0; r < 12; ++r) menu.addItem (1 + r, juce::String (tw::pitchClassName (r)), true, m.keyRoot == r);
    menu.addSeparator();
    menu.addSectionHeader ("Scale");
    for (int s = 0; s < (int) tw::ScaleType::Count; ++s)
        menu.addItem (100 + s, friendlyScale ((tw::ScaleType) s).substring (0, 1).toUpperCase() + friendlyScale ((tw::ScaleType) s).substring (1),
                      true, (int) m.scaleType == s);
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&keyBtn), [this] (int r)
    {
        if (r == 0) return;
        proc.modifyModel ([r] (tw::ProjectModel& m)
        {
            if (r == 200) m.detectKey();
            else if (r < 100) m.keyRoot = r - 1;
            else m.scaleType = (tw::ScaleType) (r - 100);
        });
        refreshAll();
        if (r < 100) showKeyMenu();   // keep it open so the scale can be picked straight after
    });
}

void ChordMapEditor::showSettingsMenu()
{
    auto m = proc.getModelSnapshot();
    juce::PopupMenu grid;
    grid.addItem (11, "1/4",  true, m.quantizeBeats >= 0.9);
    grid.addItem (12, "1/8",  true, m.quantizeBeats >= 0.45 && m.quantizeBeats < 0.9);
    grid.addItem (13, "1/16", true, m.quantizeBeats < 0.45);

    juce::PopupMenu menu;
    menu.addItem (1, "Follow FL tempo and play", true, m.syncToHost);
    menu.addItem (2, "Loop", true, proc.isLooping());
    menu.addItem (3, "Built-in sounds", true, m.builtInSound);
    menu.addSubMenu ("Grid", grid);
    menu.addSeparator();
    menu.addItem (20, "Load demo loop");
    menu.addItem (21, "Start over (clear everything)");
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&gearBtn), [this] (int r)
    {
        if (r == 0) return;
        if (r >= 20) pianoRoll.pushUndo();
        proc.modifyModel ([this, r] (tw::ProjectModel& m)
        {
            switch (r)
            {
                case 1: m.syncToHost = ! m.syncToHost; break;
                case 3: m.builtInSound = ! m.builtInSound; break;
                case 11: m.quantizeBeats = 1.0; break;
                case 12: m.quantizeBeats = 0.5; break;
                case 13: m.quantizeBeats = 0.25; break;
                case 20: m.loadDefaultStarter(); break;
                case 21: m.loadBlank(); break;
                default: break;
            }
        });
        if (r == 2) proc.setLooping (! proc.isLooping());
        refreshAll();
        if (r >= 20) pianoRoll.centerOnActiveTrack();
    });
}

void ChordMapEditor::showSwingMenu()
{
    auto m = proc.getModelSnapshot();
    juce::PopupMenu menu;
    menu.addSectionHeader ("Groove (16th swing, MPC style)");
    const int vals[] = { 50, 54, 57, 58, 62, 66 };
    const char* names[] = { "Straight", "54%  light", "57%  house shuffle", "58%  UK garage", "62%  heavy", "66%  full shuffle" };
    for (int i = 0; i < 6; ++i) menu.addItem (1 + i, names[i], true, juce::roundToInt (m.swing * 100) == vals[i]);
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&swingBtn), [this, vals] (int r) mutable
    {
        if (r == 0) return;
        const double v = vals[r - 1] / 100.0;
        proc.modifyModel ([v] (tw::ProjectModel& m) { m.swing = v; });
        refreshAll();
    });
}

void ChordMapEditor::showVoicingMenu()
{
    auto m = proc.getModelSnapshot();
    juce::PopupMenu menu;
    const char* desc[] = { "Close  (tight, as written)", "Wide  (open drop-2, pad-like)", "High  (bright, above the melody)", "Low  (warm, under the melody)" };
    for (int v = 0; v < (int) tw::Voicing::Count; ++v) menu.addItem (1 + v, desc[v], true, (int) m.voicing == v);
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&voicingBtn), [this] (int r)
    {
        if (r == 0) return;
        pianoRoll.pushUndo();
        proc.modifyModel ([r] (tw::ProjectModel& m) { m.voicing = (tw::Voicing) (r - 1); m.rebuildChordsTrack(); });
        refreshAll();
    });
}

void ChordMapEditor::showColorMenu()
{
    juce::PopupMenu menu;
    menu.addSectionHeader ("Make every chord...");
    const char* desc[] = { "Simple  (plain triads)", "7ths  (smooth, soulful)", "add9  (open, modern)", "Lush 9ths  (deep house)" };
    for (int c = 0; c < (int) tw::ChordColor::Count; ++c) menu.addItem (1 + c, desc[c]);
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&colorBtn), [this] (int r)
    {
        if (r == 0) return;
        pianoRoll.pushUndo();
        proc.modifyModel ([r] (tw::ProjectModel& m) { m.recolorChords ((tw::ChordColor) (r - 1)); });
        refreshAll();
    });
}

void ChordMapEditor::showHookMenu()
{
    juce::PopupMenu menu;
    menu.addSectionHeader ("Write a hook over your chords");
    const char* desc[] = { "Groove  (syncopated tech house)", "Garage  (2-step skips)", "Anthem  (long, singable notes)", "Bounce  (offbeat stabs)" };
    for (int st = 0; st < (int) tw::HookStyle::Count; ++st) menu.addItem (1 + st, desc[st], true, st == hookStyle);
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&hookBtn), [this] (int r)
    {
        if (r == 0) return;
        writeHook (r - 1, true);
    });
}

void ChordMapEditor::writeHook (int style, bool newSeed)
{
    hookStyle = style;
    if (newSeed) hookSeed = (uint32_t) juce::Random::getSystemRandom().nextInt();
    pianoRoll.pushUndo();
    const uint32_t seed = hookSeed;
    proc.modifyModel ([style, seed] (tw::ProjectModel& m) { m.generateHook ((tw::HookStyle) style, seed); });
    proc.setInternalPlaying (true);
    playBtn.setIcon (PillButton::Icon::Stop);
    refreshAll();
    pianoRoll.centerOnActiveTrack();
}

void ChordMapEditor::loadDemoForQA()
{
    proc.modifyModel ([] (tw::ProjectModel& m) { m.loadDefaultStarter(); });
    refreshAll();
    pianoRoll.centerOnActiveTrack();
}

void ChordMapEditor::addEmptyTrackForQA()
{
    proc.modifyModel ([] (tw::ProjectModel& m) { m.activeTrackIndex = m.addTrack ("Lead", 0xffe58fa8, tw::VoicePreset::SmoothLead, false); });
    refreshAll();
    pianoRoll.centerOnActiveTrack();
}

void ChordMapEditor::selectTrackForQA (int trackIndex)
{
    proc.modifyModel ([trackIndex] (tw::ProjectModel& m)
    {
        m.activeTrackIndex = std::clamp (trackIndex, 0, std::max (0, (int) m.tracks.size() - 1));
    });
    refreshAll();
    pianoRoll.centerOnActiveTrack();
}

void ChordMapEditor::forceRefreshUI()
{
    refreshAll();
    pianoRoll.setPlayheadBeat (proc.getPlayheadBeat());
    resized();
}

bool ChordMapEditor::keyPressed (const juce::KeyPress& key)
{
    if (key == juce::KeyPress::spaceKey) { playBtn.onClick(); return true; }
    const bool r = pianoRoll.keyPressed (key);
    if (r) refreshAll();
    return r;
}

void ChordMapEditor::timerCallback()
{
    pianoRoll.setPlayheadBeat (proc.getPlayheadBeat());
    playBtn.setIcon (proc.isPlayingNow() ? PillButton::Icon::Stop : PillButton::Icon::Play);

    const uint32_t v = proc.getModelVersion();
    if (v != lastModelVersion)
    {
        lastModelVersion = v;
        tabs.syncFromProcessor();
        pianoRoll.syncFromProcessor();
        trackTile.repaint();
        allTile.repaint();
    }
    auto m = proc.getModelSnapshot();
    if (m.syncToHost && ! bpmSlider.isMouseButtonDown())
        bpmSlider.setValue (std::round (proc.getEffectiveBpm()), juce::dontSendNotification);
}

void ChordMapEditor::paint (juce::Graphics& g)
{
    g.fillAll (twui::col::bg);

    // header
    g.setColour (twui::col::panel);
    g.fillRect (0, 0, getWidth(), HeaderH);
    g.setColour (twui::col::border);
    g.drawHorizontalLine (HeaderH - 1, 0.0f, (float) getWidth());

    // brand: a stacked-bars mark + wordmark
    {
        const float x = 18.0f, y = 18.0f;
        const float hs[] = { 10.0f, 18.0f, 24.0f, 14.0f };
        for (int i = 0; i < 4; ++i)
        {
            g.setColour (i == 2 ? twui::col::teal : twui::col::ink.withAlpha (0.85f));
            g.fillRoundedRectangle (x + i * 6.0f, y + 24.0f - hs[i], 4.0f, hs[i], 2.0f);
        }
        g.setColour (twui::col::ink);
        g.setFont (fonts.blk (17.0f));
        g.drawText ("ChordMap", 50, 12, 110, 22, juce::Justification::centredLeft);
        g.setColour (twui::col::dim);
        g.setFont (fonts.caps (8.5f));
        g.drawText ("BY TOKENWISE", 51, 32, 110, 12, juce::Justification::centredLeft);
    }

    // tab row
    auto tabRow = juce::Rectangle<int> (0, HeaderH, getWidth(), TabsH);
    g.setColour (twui::col::bg);
    g.fillRect (tabRow);
    g.setColour (twui::col::border);
    g.drawHorizontalLine (HeaderH + TabsH - 1, 0.0f, (float) getWidth());

    auto m = proc.getModelSnapshot();
    if (const auto* t = m.activeTrack())
    {
        const bool bass = t->preset == tw::VoicePreset::WarmSubBass && ! t->isChordTrack;
        const PillButton* first = t->isChordTrack ? styleBtns.getFirst() : (bass ? bassBtns.getFirst() : nullptr);
        if (first != nullptr && first->isVisible())
        {
            g.setColour (twui::col::dim);
            g.setFont (fonts.med (12.0f));
            g.drawText (t->isChordTrack ? "Rhythm" : (m.progression.empty() ? "Bass from chords (add chords first)" : "Bass from chords"),
                        first->getX() - 230, HeaderH, 222, TabsH, juce::Justification::centredRight);
        }
    }

    // footer
    auto foot = juce::Rectangle<int> (0, getHeight() - FooterH, getWidth(), FooterH);
    g.setColour (twui::col::panel);
    g.fillRect (foot);
    g.setColour (twui::col::border);
    g.drawHorizontalLine (foot.getY(), 0.0f, (float) getWidth());
    g.setColour (twui::col::sub);
    g.setFont (fonts.med (12.0f));
    g.drawText ("Track volume", trackVol.getX() - 96, foot.getY(), 90, FooterH, juce::Justification::centredRight);
}

void ChordMapEditor::layoutTools()
{
    auto m = proc.getModelSnapshot();
    const auto* t = m.activeTrack();
    const bool chords = t != nullptr && t->isChordTrack;
    const bool bass = t != nullptr && ! chords && t->preset == tw::VoicePreset::WarmSubBass;
    const bool melodic = t != nullptr && ! chords && ! bass;

    int right = getWidth() - 16;
    const int y = HeaderH + 9, h = TabsH - 18;
    auto placeRight = [&] (juce::Component& c, int w) { c.setBounds (right - w, y, w, h); right -= w + 6; };

    lockBtn.setVisible (! chords);
    if (! chords) { placeRight (lockBtn, 100); right -= 8; }

    for (auto* b : styleBtns) b->setVisible (chords);
    for (auto* b : bassBtns) b->setVisible (bass);
    voicingBtn.setVisible (chords);
    colorBtn.setVisible (chords);
    followBtn.setVisible (bass);
    hookBtn.setVisible (melodic);
    newTakeBtn.setVisible (melodic && t != nullptr && ! t->notes.empty());

    if (chords)
    {
        placeRight (colorBtn, 84);
        placeRight (voicingBtn, 132);
        right -= 10;
        for (int i = styleBtns.size(); --i >= 0;) placeRight (*styleBtns[i], 62);
    }
    if (bass)
    {
        placeRight (followBtn, 116);
        right -= 10;
        for (int i = bassBtns.size(); --i >= 0;) placeRight (*bassBtns[i], 70);
        for (auto* b : bassBtns) b->setEnabled (! m.progression.empty());
        followBtn.setEnabled (! m.progression.empty());
    }
    if (melodic)
    {
        if (newTakeBtn.isVisible()) placeRight (newTakeBtn, 104);
        placeRight (hookBtn, 136);
    }
}

void ChordMapEditor::resized()
{
    const int w = getWidth(), h = getHeight();

    // header: transport + song settings on the left, actions on the right
    int x = 176;
    const int y = 13, bh = 34;
    playBtn.setBounds (x, y, bh, bh);        x += bh + 10;
    bpmSlider.setBounds (x, y, 92, bh);      x += 92 + 8;
    keyBtn.setBounds (x, y, 132, bh);        x += 132 + 8;
    bars4Btn.setBounds (x, y, 62, bh);       x += 62 + 4;
    bars8Btn.setBounds (x, y, 62, bh);       x += 62 + 8;
    swingBtn.setBounds (x, y, 116, bh);

    int r = w - 16;
    gearBtn.setBounds (r - bh, y, bh, bh);   r -= bh + 6;
    redoBtn.setBounds (r - bh, y, bh, bh);   r -= bh + 6;
    undoBtn.setBounds (r - bh, y, bh, bh);   r -= bh + 14;
    suggestBtn.setBounds (r - 156, y, 156, bh);

    tabs.setBounds (16, HeaderH, std::min (tabs.preferredWidth(), w / 2), TabsH);
    layoutTools();

    const int mainY = HeaderH + TabsH;
    const int mainH = h - mainY - FooterH;
    const int sw = suggestOpen ? SuggestW : 0;
    pianoRoll.setBounds (0, mainY, w - sw, mainH);
    suggest.setBounds (w - SuggestW, mainY, SuggestW, mainH);

    const int fy = h - FooterH + 9, fh = FooterH - 18;
    trackTile.setBounds (16, fy, 210, fh);
    allTile.setBounds (234, fy, 210, fh);
    trackVol.setBounds (w - 16 - 160, fy, 160, fh);
}
