#include "ChordBubblePalette.h"
#include <algorithm>
#include <cmath>

ChordBubblePalette::ChordBubblePalette (ChordMapProcessor& processor, const twui::Fonts& f)
    : proc (processor), fonts (f)
{
    setInterceptsMouseClicks (true, true);
}

void ChordBubblePalette::refreshMatches (const std::vector<int>& selectedNoteIds)
{
    auto snap = proc.getModelSnapshot();
    cachedKeyRoot = snap.keyRoot;
    cachedScale = snap.scaleType;
    cachedNumBars = snap.numBars;

    int ti = snap.activeTrackIndex;
    if (ti < 0 || ti >= (int) snap.tracks.size()) ti = 0;

    // If active track is the Chords track, match against Ostinato or first non-chord track with notes
    if (ti < (int) snap.tracks.size() && snap.tracks[(size_t) ti].isChordTrack)
    {
        for (int i = 0; i < (int) snap.tracks.size(); ++i)
        {
            if (! snap.tracks[(size_t) i].isChordTrack && ! snap.tracks[(size_t) i].notes.empty())
            {
                ti = i;
                break;
            }
        }
    }

    auto notes = snap.collectNotesForMatching (ti, selectedNoteIds);
    sourceLabel = (ti < (int) snap.tracks.size()) ? juce::String (snap.tracks[(size_t) ti].name) : "Track";
    if (! selectedNoteIds.empty())
        sourceLabel += " (Selected)";

    allMatches = tw::findMatchingChords (notes, snap.keyRoot, snap.scaleType);
    rebuildLayout();
    repaint();
}

void ChordBubblePalette::resized()
{
    auto r = getLocalBounds();
    headerRect = r.removeFromTop (44);
    footerRect = r.removeFromBottom (46);
    canvasRect = r.reduced (14, 6);

    closeBtnRect = juce::Rectangle<int> (headerRect.getRight() - 86, headerRect.getY() + 9, 72, 26);
    filterAllRect = juce::Rectangle<int> (closeBtnRect.getX() - 150, headerRect.getY() + 9, 54, 26);
    filterDiatonicRect = juce::Rectangle<int> (filterAllRect.getRight() + 6, headerRect.getY() + 9, 80, 26);

    barBtnRects.clear();
    int bw = 54;
    int totalW = cachedNumBars * (bw + 6);
    int bx = footerRect.getRight() - totalW - 12;
    for (int i = 0; i < cachedNumBars; ++i)
    {
        barBtnRects.push_back ({ bx + i * (bw + 6), footerRect.getY() + 10, bw, 26 });
    }

    rebuildLayout();
}

void ChordBubblePalette::rebuildLayout()
{
    bubbles.clear();
    if (allMatches.empty() || canvasRect.isEmpty()) return;

    std::vector<tw::ChordMatch> filtered;
    for (const auto& m : allMatches)
    {
        if (diatonicOnly && m.diatonicFit < 0.99f) continue;
        filtered.push_back (m);
    }
    if (filtered.empty()) filtered = allMatches;

    auto palette = tw::selectBubblePalette (filtered, cachedKeyRoot, cachedScale, 24);
    if (palette.empty()) return;

    // Organize into clean columns by chord root (like Klimper's bubble matrix)
    std::vector<int> colRoots;
    for (const auto& m : palette)
    {
        if (std::find (colRoots.begin(), colRoots.end(), m.chord.root) == colRoots.end())
            colRoots.push_back (m.chord.root);
    }

    const int numCols = std::max (1, (int) colRoots.size());
    const float colW = (float) canvasRect.getWidth() / (float) numCols;

    // Group items per column
    std::vector<std::vector<tw::ChordMatch>> cols ((size_t) numCols);
    for (const auto& m : palette)
    {
        auto it = std::find (colRoots.begin(), colRoots.end(), m.chord.root);
        int ci = (int) std::distance (colRoots.begin(), it);
        cols[(size_t) ci].push_back (m);
    }

    int maxRows = 1;
    for (const auto& c : cols)
        maxRows = std::max (maxRows, (int) c.size());

    const float rowH = (float) canvasRect.getHeight() / (float) std::max (1, maxRows);
    const float maxAllowedR = std::min (colW, rowH) * 0.44f;
    const float minR = std::clamp (maxAllowedR * 0.56f, 18.0f, 28.0f);
    const float maxR = std::clamp (maxAllowedR, 28.0f, 44.0f);

    for (int ci = 0; ci < numCols; ++ci)
    {
        const auto& colItems = cols[(size_t) ci];
        float cx = (float) canvasRect.getX() + (ci + 0.5f) * colW;
        float startY = (float) canvasRect.getY() + ((float) (maxRows - (int) colItems.size()) * 0.5f) * rowH;

        for (int ri = 0; ri < (int) colItems.size(); ++ri)
        {
            const auto& m = colItems[(size_t) ri];
            float cy = startY + (ri + 0.5f) * rowH;
            float radius = minR + (maxR - minR) * std::clamp (m.fitScore, 0.0f, 1.0f);
            bubbles.push_back ({ m, { cx, cy }, radius });
        }
    }

    if (selectedIndex >= (int) bubbles.size())
        selectedIndex = bubbles.empty() ? -1 : 0;
}

int ChordBubblePalette::bubbleAt (juce::Point<float> pt) const
{
    for (int i = 0; i < (int) bubbles.size(); ++i)
    {
        if (bubbles[(size_t) i].center.getDistanceFrom (pt) <= bubbles[(size_t) i].radius + 2.0f)
            return i;
    }
    return -1;
}

void ChordBubblePalette::paint (juce::Graphics& g)
{
    auto bounds = getLocalBounds().toFloat();

    // Rich translucent midnight-navy overlay
    g.setColour (twui::col::bg.withAlpha (0.96f));
    g.fillRect (bounds);

    // Subtle top divider accent
    g.setColour (twui::col::teal.withAlpha (0.45f));
    g.fillRect (0.0f, 0.0f, bounds.getWidth(), 1.5f);

    // Header bar
    g.setColour (twui::col::panel);
    g.fillRect (headerRect);
    g.setColour (twui::col::border);
    g.drawHorizontalLine (headerRect.getBottom() - 1, 0.0f, bounds.getWidth());

    g.setColour (twui::col::ink);
    g.setFont (fonts.bld (14.0f));
    g.drawText ("MATCHING CHORDS", headerRect.getX() + 16, headerRect.getY(), 170, headerRect.getHeight(), juce::Justification::centredLeft);

    g.setColour (twui::col::sub);
    g.setFont (fonts.med (11.5f));
    g.drawText (juce::String::fromUTF8 ("Bigger bubble = stronger harmony fit  \xc2\xb7  Click to audition  \xc2\xb7  Drag onto a bar above"),
                headerRect.getX() + 178, headerRect.getY(), headerRect.getWidth() - 420, headerRect.getHeight(),
                juce::Justification::centredLeft, true);

    // Filter pills + Close button
    auto drawPill = [&] (juce::Rectangle<int> r, const juce::String& text, bool active, juce::Colour accent)
    {
        g.setColour (active ? accent.withAlpha (0.20f) : twui::col::card);
        g.fillRoundedRectangle (r.toFloat(), 5.0f);
        g.setColour (active ? accent : twui::col::border);
        g.drawRoundedRectangle (r.toFloat().reduced (0.5f), 5.0f, 1.0f);
        g.setColour (active ? accent : twui::col::sub);
        g.setFont (fonts.bld (11.0f));
        g.drawText (text, r, juce::Justification::centred);
    };

    drawPill (filterAllRect, "All", ! diatonicOnly, twui::col::teal);
    drawPill (filterDiatonicRect, "Diatonic", diatonicOnly, twui::col::teal);
    drawPill (closeBtnRect, "Close", false, twui::col::slate);

    // Subtle column separators in canvas
    g.setColour (twui::col::gridLine.withAlpha (0.35f));
    for (int i = 1; i < 7; ++i)
    {
        float x = (float) canvasRect.getX() + (float) canvasRect.getWidth() * (float) i / 7.0f;
        g.drawVerticalLine ((int) x, (float) canvasRect.getY() + 6.0f, (float) canvasRect.getBottom() - 6.0f);
    }

    // Draw chord bubbles
    for (int i = 0; i < (int) bubbles.size(); ++i)
    {
        const auto& b = bubbles[(size_t) i];
        const bool isHover = (i == hoverIndex);
        const bool isSel   = (i == selectedIndex);
        const auto baseCol = twui::col::forCategory (b.match.category);

        float r = b.radius + (isHover ? 3.0f : 0.0f);
        auto circle = juce::Rectangle<float> (b.center.x - r, b.center.y - r, r * 2.0f, r * 2.0f);

        // Soft outer glow for high-fit or hovered/selected bubbles
        if (isHover || isSel || b.match.fitScore > 0.80f)
        {
            float glowAlpha = isHover ? 0.28f : (isSel ? 0.22f : 0.11f);
            g.setColour (baseCol.withAlpha (glowAlpha));
            g.fillEllipse (circle.expanded (6.0f));
        }

        // Radial gradient fill for lush Klimper-like depth
        juce::ColourGradient grad (baseCol.withAlpha (isSel ? 0.42f : (isHover ? 0.36f : 0.24f)),
                                   b.center.x - r * 0.25f, b.center.y - r * 0.3f,
                                   baseCol.withAlpha (isSel ? 0.18f : 0.10f),
                                   b.center.x + r * 0.5f, b.center.y + r * 0.6f, true);
        g.setGradientFill (grad);
        g.fillEllipse (circle);

        // Crisp ring border
        g.setColour (baseCol.withAlpha (isHover || isSel ? 0.95f : (0.45f + 0.40f * b.match.fitScore)));
        g.drawEllipse (circle.reduced (0.75f), (isHover || isSel) ? 2.0f : 1.25f);

        // Chord name text
        juce::String label (tw::chordDisplayName (b.match.chord));
        float fontSize = std::clamp (r * 0.42f, 11.0f, 16.0f);
        if (label.length() >= 6) fontSize *= 0.86f;

        g.setColour (twui::col::ink);
        g.setFont (fonts.bld (fontSize));
        auto textRect = circle.reduced (3.0f);
        bool showPct = isHover || isSel || b.radius >= 34.0f;
        if (showPct)
        {
            auto nameR = juce::Rectangle<float> (b.center.x - r + 3.0f, b.center.y - 13.0f, (r - 3.0f) * 2.0f, 18.0f);
            auto pctR  = juce::Rectangle<float> (b.center.x - r + 3.0f, b.center.y + 5.0f,  (r - 3.0f) * 2.0f, 13.0f);
            g.drawText (label, nameR, juce::Justification::centred, false);
            g.setColour (baseCol.brighter (0.25f));
            g.setFont (fonts.mon (9.5f));
            int pct = juce::roundToInt (b.match.fitScore * 100.0f);
            g.drawText (juce::String (pct) + "%", pctR, juce::Justification::centred, false);
        }
        else
        {
            g.drawText (label, textRect, juce::Justification::centred, false);
        }
    }

    // Footer status bar (Key · Scale · Match Source + quick Place-at-Bar buttons)
    g.setColour (twui::col::panel);
    g.fillRect (footerRect);
    g.setColour (twui::col::border);
    g.drawHorizontalLine (footerRect.getY(), 0.0f, bounds.getWidth());

    // Legend dots + Key/Scale/Mode readout
    juce::String status = juce::String (tw::pitchClassName (cachedKeyRoot))
                        + juce::String::fromUTF8 ("  \xc2\xb7  ") + tw::scaleName (cachedScale)
                        + juce::String::fromUTF8 ("  \xc2\xb7  Match Notes (") + sourceLabel + ")";
    g.setColour (twui::col::ink);
    g.setFont (fonts.med (12.0f));
    g.drawText (status, footerRect.getX() + 16, footerRect.getY(), 360, footerRect.getHeight(), juce::Justification::centredLeft);

    // Selected chord preview badge
    int activeIdx = (hoverIndex >= 0) ? hoverIndex : selectedIndex;
    if (activeIdx >= 0 && activeIdx < (int) bubbles.size())
    {
        const auto& bm = bubbles[(size_t) activeIdx].match;
        juce::String info = juce::String (tw::chordDisplayName (bm.chord))
                          + " (" + juce::String (juce::roundToInt (bm.fitScore * 100.0f)) + juce::String::fromUTF8 ("% fit)  \xe2\x86\x92  Insert:");
        g.setColour (twui::col::sub);
        g.setFont (fonts.med (11.5f));
        int rightEdge = barBtnRects.empty() ? footerRect.getRight() - 16 : barBtnRects.front().getX() - 10;
        g.drawText (info, footerRect.getX() + 370, footerRect.getY(),
                    std::max (0, rightEdge - (footerRect.getX() + 370)), footerRect.getHeight(),
                    juce::Justification::centredRight, true);
    }

    for (int i = 0; i < (int) barBtnRects.size(); ++i)
    {
        drawPill (barBtnRects[(size_t) i], "Bar " + juce::String (i + 1), i == targetBarIndex, twui::col::teal);
    }
}

void ChordBubblePalette::mouseMove (const juce::MouseEvent& e)
{
    int idx = bubbleAt (e.position);
    if (idx != hoverIndex)
    {
        hoverIndex = idx;
        setMouseCursor (idx >= 0 ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
        repaint();
    }
}

void ChordBubblePalette::mouseExit (const juce::MouseEvent&)
{
    if (hoverIndex != -1)
    {
        hoverIndex = -1;
        setMouseCursor (juce::MouseCursor::NormalCursor);
        repaint();
    }
}

void ChordBubblePalette::mouseDown (const juce::MouseEvent& e)
{
    dragStarted = false;
    auto pt = e.getPosition();

    if (closeBtnRect.contains (pt))
    {
        if (onCloseRequested) onCloseRequested();
        return;
    }
    if (filterAllRect.contains (pt))
    {
        diatonicOnly = false;
        rebuildLayout();
        repaint();
        return;
    }
    if (filterDiatonicRect.contains (pt))
    {
        diatonicOnly = true;
        rebuildLayout();
        repaint();
        return;
    }

    for (int i = 0; i < (int) barBtnRects.size(); ++i)
    {
        if (barBtnRects[(size_t) i].contains (pt))
        {
            targetBarIndex = i;
            if (selectedIndex >= 0 && selectedIndex < (int) bubbles.size())
            {
                const auto& ch = bubbles[(size_t) selectedIndex].match.chord;
                proc.auditionChord (ch);
                if (onPlaceChordAtBar) onPlaceChordAtBar (i, ch);
                targetBarIndex = (i + 1) % std::max (1, cachedNumBars);
            }
            repaint();
            return;
        }
    }

    int idx = bubbleAt (e.position);
    if (idx >= 0)
    {
        selectedIndex = idx;
        proc.auditionChord (bubbles[(size_t) idx].match.chord);
        repaint();
    }
}

void ChordBubblePalette::mouseDrag (const juce::MouseEvent& e)
{
    if (dragStarted || e.getDistanceFromDragStart() < 6) return;
    if (selectedIndex < 0 || selectedIndex >= (int) bubbles.size()) return;

    if (auto* ddc = juce::DragAndDropContainer::findParentDragContainerFor (this))
    {
        dragStarted = true;
        const auto& ch = bubbles[(size_t) selectedIndex].match.chord;
        juce::String desc = "CHORD:" + juce::String (ch.root) + ":" + juce::String ((int) ch.quality);
        ddc->startDragging (desc, this);
    }
}

void ChordBubblePalette::mouseDoubleClick (const juce::MouseEvent& e)
{
    int idx = bubbleAt (e.position);
    if (idx >= 0 && onPlaceChordAtBar)
    {
        onPlaceChordAtBar (targetBarIndex, bubbles[(size_t) idx].match.chord);
        targetBarIndex = (targetBarIndex + 1) % std::max (1, cachedNumBars);
        repaint();
    }
}
