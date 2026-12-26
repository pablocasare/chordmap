#include "AudioEngine.h"
#include "MidiExporter.h"
#include "MusicTheory.h"
#include "ProjectModel.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <iostream>
#include <vector>

static int gFailures = 0;

static void check (bool cond, const char* msg)
{
    if (cond)
        std::printf ("PASS: %s\n", msg);
    else
    {
        std::printf ("FAIL: %s\n", msg);
        ++gFailures;
    }
}

int main()
{
    // 1. Scale & Pitch tests
    {
        auto cLyd = tw::scaleIntervals (tw::ScaleType::Lydian);
        check (cLyd.size() == 7 && cLyd[3] == 6, "C Lydian has raised 4th (F#)");
        check (tw::isPitchInScale (66, 0, tw::ScaleType::Lydian), "F#4 is in C Lydian");
        check (! tw::isPitchInScale (65, 0, tw::ScaleType::Lydian), "F4 is outside C Lydian");
        check (tw::chordDisplayName ({ 4, tw::ChordQuality::MinAdd9 }) == "Emadd9", "Chord display name Emadd9");
    }

    // 2. Chord Matching Algorithm & Bubble Sizing on C Lydian 3-note ostinato
    {
        tw::ProjectModel model; // Default starter is C Lydian with G4/B4/D5/E4 ostinato
        auto notes = model.collectNotesForMatching (1, {});
        check (! notes.empty(), "Starter Ostinato has notes for matching");

        auto matches = tw::findMatchingChords (notes, model.keyRoot, model.scaleType);
        check (matches.size() == 12 * (size_t) tw::ChordQuality::Count, "Scores all 180 chord candidates");
        check (matches.front().fitScore >= 0.99f && matches.back().fitScore <= 0.01f, "fitScore normalized across [0, 1]");

        auto findScore = [&] (int root, tw::ChordQuality q) -> float
        {
            for (const auto& m : matches)
                if (m.chord.root == root && m.chord.quality == q) return m.fitScore;
            return -1.0f;
        };

        float gAdd9   = findScore (7, tw::ChordQuality::Add9);
        float em7     = findScore (4, tw::ChordQuality::Min7);
        float emAdd9  = findScore (4, tw::ChordQuality::MinAdd9);
        float csMin   = findScore (1, tw::ChordQuality::Minor); // C#m clashes heavily

        std::printf ("  Scores: Gadd9=%.3f  Em7=%.3f  Emadd9=%.3f  C#m=%.3f\n", gAdd9, em7, emAdd9, csMin);
        check (gAdd9 > 0.75f && em7 > 0.75f && emAdd9 > 0.70f, "In-harmony chords (Gadd9/Em7/Emadd9) score high");
        check (csMin < 0.35f, "Clashing chord (C#m) penalized heavily");

        auto palette = tw::selectBubblePalette (matches, model.keyRoot, model.scaleType, 24);
        check (palette.size() == 24, "Bubble palette selects 24 balanced chords");
    }

    // 3. Smooth Voice-Leading
    {
        tw::ProjectModel model;
        const auto& chordTr = model.tracks[0];
        check (chordTr.isChordTrack && chordTr.notes.size() >= 12, "Chords track auto-populated from progression");

        int minP = 127, maxP = 0;
        for (const auto& n : chordTr.notes)
        {
            minP = std::min (minP, n.pitch);
            maxP = std::max (maxP, n.pitch);
        }
        check (minP >= 44 && maxP <= 78, "Voice-led chords stay in warm mid register");

        // Verify bar 1 -> bar 2 voice movement is smooth
        auto v1 = tw::voiceChord ({ 0, tw::ChordQuality::Add9 }, 0, {}, 57);
        auto v2 = tw::voiceChord ({ 7, tw::ChordQuality::Add9 }, 0, v1, 57);
        double avgMove = 0.0;
        for (int p : v2)
        {
            int best = 100;
            for (int q : v1) best = std::min (best, std::abs (p - q));
            avgMove += best;
        }
        avgMove /= (double) v2.size();
        std::printf ("  Avg voice movement Cadd9 -> Gadd9: %.2f semitones\n", avgMove);
        check (avgMove <= 2.5, "Voice leading minimizes semitone jumps");
    }

    // 4. Standard MIDI File (.mid) Export Validity
    {
        tw::ProjectModel model;
        auto single = tw::buildMidiBytes (model, 1);
        check (single.size() > 40, "Single-track MIDI has valid size");
        check (single[0] == 'M' && single[1] == 'T' && single[2] == 'h' && single[3] == 'd', "SMF header MThd present");
        check (single[8] == 0 && single[9] == 0, "Single track uses SMF Format 0");
        check (single[10] == 0 && single[11] == 1, "Single track header reports 1 track");
        check (single[single.size() - 3] == 0xff && single[single.size() - 2] == 0x2f && single[single.size() - 1] == 0x00,
               "Ends with End-of-Track meta event");

        auto all = tw::buildMidiBytes (model, -1);
        check (all.size() > single.size(), "All-tracks MIDI larger than single track");
        check (all[8] == 0 && all[9] == 1, "All-tracks export uses SMF Format 1");
        check (all[10] == 0 && all[11] == 4, "All-tracks export contains all 4 tracks");
    }

    // 5. Built-in Polyphonic AudioEngine Sanity
    {
        tw::AudioEngine eng;
        eng.prepare (48000.0);
        eng.noteOn (1, 60, 0.8f, tw::VoicePreset::WarmEPiano, 0.8f, 4800);
        eng.noteOn (1, 64, 0.8f, tw::VoicePreset::WarmEPiano, 0.8f, 4800);
        eng.noteOn (1, 67, 0.8f, tw::VoicePreset::WarmEPiano, 0.8f, 4800);
        eng.noteOn (2, 36, 0.9f, tw::VoicePreset::WarmSubBass, 0.8f, 4800);

        std::vector<float> L (2048, 0.0f), R (2048, 0.0f);
        eng.renderBlock (L.data(), R.data(), 2048, 0.85f);

        float peak = 0.0f;
        bool finite = true;
        for (int i = 0; i < 2048; ++i)
        {
            if (! std::isfinite (L[(size_t) i]) || ! std::isfinite (R[(size_t) i])) finite = false;
            peak = std::max (peak, std::max (std::abs (L[(size_t) i]), std::abs (R[(size_t) i])));
        }
        std::printf ("  AudioEngine chord+bass peak: %.3f\n", peak);
        check (finite && peak > 0.05f && peak < 0.95f, "AudioEngine renders clean warm non-clipping stereo audio");
    }

    std::printf ("\nUnit tests finished with %d failure(s).\n", gFailures);
    return gFailures;
}
