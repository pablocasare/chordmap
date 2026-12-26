#include "MusicTheory.h"
#include <algorithm>
#include <cmath>
#include <limits>
#include <numeric>

namespace tw
{

const char* pitchClassName (int pc, bool preferFlats)
{
    static constexpr const char* sharps[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    static constexpr const char* flats[12]  = { "C", "Db", "D", "Eb", "E", "F", "Gb", "G", "Ab", "A", "Bb", "B" };
    int idx = ((pc % 12) + 12) % 12;
    return preferFlats ? flats[idx] : sharps[idx];
}

std::string midiNoteName (int midiPitch, bool preferFlats)
{
    int octave = (midiPitch / 12) - 1;
    return std::string (pitchClassName (midiPitch % 12, preferFlats)) + std::to_string (octave);
}

const char* scaleName (ScaleType s)
{
    switch (s)
    {
        case ScaleType::Major:           return "Major";
        case ScaleType::NaturalMinor:    return "Natural Minor";
        case ScaleType::Dorian:          return "Dorian";
        case ScaleType::Phrygian:        return "Phrygian";
        case ScaleType::Lydian:          return "Lydian";
        case ScaleType::Mixolydian:      return "Mixolydian";
        case ScaleType::HarmonicMinor:   return "Harmonic Minor";
        case ScaleType::MelodicMinor:    return "Melodic Minor";
        case ScaleType::MinorPentatonic: return "Minor Pentatonic";
        default:                         return "Major";
    }
}

const char* chordQualitySuffix (ChordQuality q)
{
    switch (q)
    {
        case ChordQuality::Major:   return "";
        case ChordQuality::Minor:   return "m";
        case ChordQuality::Maj7:    return "maj7";
        case ChordQuality::Min7:    return "m7";
        case ChordQuality::Dom7:    return "7";
        case ChordQuality::Add9:    return "add9";
        case ChordQuality::MinAdd9: return "madd9";
        case ChordQuality::Maj9:    return "maj9";
        case ChordQuality::Min9:    return "m9";
        case ChordQuality::Sixth:   return "6";
        case ChordQuality::Min6:    return "m6";
        case ChordQuality::Sus2:    return "sus2";
        case ChordQuality::Sus4:    return "sus4";
        case ChordQuality::Dim:     return "dim";
        case ChordQuality::Min7b5:  return "m7b5";
        default:                    return "";
    }
}

std::string chordDisplayName (const ChordSpec& c, bool preferFlats)
{
    return std::string (pitchClassName (c.root, preferFlats)) + chordQualitySuffix (c.quality);
}

std::vector<int> scaleIntervals (ScaleType s)
{
    switch (s)
    {
        case ScaleType::Major:           return { 0, 2, 4, 5, 7, 9, 11 };
        case ScaleType::NaturalMinor:    return { 0, 2, 3, 5, 7, 8, 10 };
        case ScaleType::Dorian:          return { 0, 2, 3, 5, 7, 9, 10 };
        case ScaleType::Phrygian:        return { 0, 1, 3, 5, 7, 8, 10 };
        case ScaleType::Lydian:          return { 0, 2, 4, 6, 7, 9, 11 };
        case ScaleType::Mixolydian:      return { 0, 2, 4, 5, 7, 9, 10 };
        case ScaleType::HarmonicMinor:   return { 0, 2, 3, 5, 7, 8, 11 };
        case ScaleType::MelodicMinor:    return { 0, 2, 3, 5, 7, 9, 11 };
        case ScaleType::MinorPentatonic: return { 0, 3, 5, 7, 10 };
        default:                         return { 0, 2, 4, 5, 7, 9, 11 };
    }
}

std::vector<int> chordIntervals (ChordQuality q)
{
    switch (q)
    {
        case ChordQuality::Major:   return { 0, 4, 7 };
        case ChordQuality::Minor:   return { 0, 3, 7 };
        case ChordQuality::Maj7:    return { 0, 4, 7, 11 };
        case ChordQuality::Min7:    return { 0, 3, 7, 10 };
        case ChordQuality::Dom7:    return { 0, 4, 7, 10 };
        case ChordQuality::Add9:    return { 0, 4, 7, 14 };
        case ChordQuality::MinAdd9: return { 0, 3, 7, 14 };
        case ChordQuality::Maj9:    return { 0, 4, 7, 11, 14 };
        case ChordQuality::Min9:    return { 0, 3, 7, 10, 14 };
        case ChordQuality::Sixth:   return { 0, 4, 7, 9 };
        case ChordQuality::Min6:    return { 0, 3, 7, 9 };
        case ChordQuality::Sus2:    return { 0, 2, 7 };
        case ChordQuality::Sus4:    return { 0, 5, 7 };
        case ChordQuality::Dim:     return { 0, 3, 6 };
        case ChordQuality::Min7b5:  return { 0, 3, 6, 10 };
        default:                    return { 0, 4, 7 };
    }
}

ChordCategory chordCategory (ChordQuality q)
{
    switch (q)
    {
        case ChordQuality::Major:
        case ChordQuality::Maj7:
        case ChordQuality::Add9:
        case ChordQuality::Maj9:
        case ChordQuality::Sixth:
            return ChordCategory::Major;

        case ChordQuality::Minor:
        case ChordQuality::Min7:
        case ChordQuality::MinAdd9:
        case ChordQuality::Min9:
        case ChordQuality::Min6:
            return ChordCategory::Minor;

        case ChordQuality::Dom7:
        case ChordQuality::Sus2:
        case ChordQuality::Sus4:
        case ChordQuality::Dim:
        case ChordQuality::Min7b5:
        default:
            return ChordCategory::DominantExtended;
    }
}

bool isPitchInScale (int midiPitch, int keyRoot, ScaleType scale)
{
    int pc = (((midiPitch - keyRoot) % 12) + 12) % 12;
    auto ivs = scaleIntervals (scale);
    return std::find (ivs.begin(), ivs.end(), pc) != ivs.end();
}

bool isPitchInChord (int midiPitch, const ChordSpec& chord)
{
    int pc = (((midiPitch - chord.root) % 12) + 12) % 12;
    auto ivs = chordIntervals (chord.quality);
    for (int iv : ivs)
        if ((iv % 12) == pc)
            return true;
    return false;
}

bool isPitchChordRoot (int midiPitch, const ChordSpec& chord)
{
    int pc = ((midiPitch % 12) + 12) % 12;
    int r  = ((chord.root % 12) + 12) % 12;
    return pc == r;
}

std::vector<ChordMatch> findMatchingChords (const std::vector<WeightedPitch>& notes,
                                            int keyRoot,
                                            ScaleType scale)
{
    std::array<double, 12> pcWeights {};
    double totalWeight = 0.0;
    for (const auto& n : notes)
    {
        double w = std::max (0.05, n.durationBeats);
        int pc = ((n.midiPitch % 12) + 12) % 12;
        pcWeights[(size_t) pc] += w;
        totalWeight += w;
    }

    std::array<bool, 12> inScale {};
    for (int iv : scaleIntervals (scale))
        inScale[(size_t) ((keyRoot + iv) % 12)] = true;

    struct RawScore
    {
        ChordMatch match;
        double raw = 0.0;
    };

    std::vector<RawScore> scored;
    scored.reserve (12 * (int) ChordQuality::Count);

    for (int root = 0; root < 12; ++root)
    {
        for (int qIdx = 0; qIdx < (int) ChordQuality::Count; ++qIdx)
        {
            auto q = static_cast<ChordQuality> (qIdx);
            ChordSpec spec { root, q };
            auto ivs = chordIntervals (q);

            std::array<double, 12> toneStrength {};
            int diatonicTones = 0;
            for (size_t i = 0; i < ivs.size(); ++i)
            {
                int pc = (root + ivs[i]) % 12;
                double strength = (i == 0) ? 1.00 : (i <= 2 ? 0.94 : (i == 3 ? 0.85 : 0.78));
                toneStrength[(size_t) pc] = std::max (toneStrength[(size_t) pc], strength);
                if (inScale[(size_t) pc])
                    ++diatonicTones;
            }
            double diatonicFit = ivs.empty() ? 0.0 : (double) diatonicTones / (double) ivs.size();

            double overlapSum = 0.0;
            double clashSum = 0.0;

            if (totalWeight > 0.0)
            {
                for (int pc = 0; pc < 12; ++pc)
                {
                    double w = pcWeights[(size_t) pc];
                    if (w <= 0.0) continue;

                    if (toneStrength[(size_t) pc] > 0.0)
                    {
                        overlapSum += w * toneStrength[(size_t) pc];
                    }
                    else
                    {
                        // Check minor-2nd (1 semitone) clash against any chord tone
                        int prevPc = (pc + 11) % 12;
                        int nextPc = (pc + 1) % 12;
                        bool m2Clash = (toneStrength[(size_t) prevPc] > 0.0) || (toneStrength[(size_t) nextPc] > 0.0);
                        if (m2Clash)
                            clashSum += w * 1.0;
                        else
                            clashSum += w * 0.28; // non-chord tone, non-clashing color tone
                    }
                }
            }

            double overlapRatio = (totalWeight > 0.0) ? (overlapSum / totalWeight) : diatonicFit;
            double clashPenalty = (totalWeight > 0.0) ? std::min (1.0, clashSum / totalWeight) : 0.0;

            // Slight preference for rich modern electronic voicings (add9, m7, maj7, m9) when tied,
            // and small root-in-scale bonus.
            double rootBonus = inScale[(size_t) root] ? 0.08 : -0.10;
            double modernColorBonus = 0.0;
            if (q == ChordQuality::Add9 || q == ChordQuality::MinAdd9 || q == ChordQuality::Maj7
                || q == ChordQuality::Min7 || q == ChordQuality::Min9 || q == ChordQuality::Maj9)
                modernColorBonus = 0.025;

            double raw = 0.58 * overlapRatio
                       + 0.34 * diatonicFit
                       - 0.32 * clashPenalty
                       + rootBonus
                       + modernColorBonus;

            ChordMatch cm;
            cm.chord = spec;
            cm.overlapRatio = (float) std::clamp (overlapRatio, 0.0, 1.0);
            cm.diatonicFit  = (float) std::clamp (diatonicFit, 0.0, 1.0);
            cm.clashPenalty = (float) std::clamp (clashPenalty, 0.0, 1.0);
            cm.category     = chordCategory (q);

            scored.push_back ({ cm, raw });
        }
    }

    double minRaw = std::numeric_limits<double>::max();
    double maxRaw = std::numeric_limits<double>::lowest();
    for (const auto& s : scored)
    {
        minRaw = std::min (minRaw, s.raw);
        maxRaw = std::max (maxRaw, s.raw);
    }

    double span = std::max (0.001, maxRaw - minRaw);
    std::vector<ChordMatch> result;
    result.reserve (scored.size());
    for (auto& s : scored)
    {
        double norm = (s.raw - minRaw) / span;
        // Apply a gentle power curve so top matches stand out clearly in bubble size
        double curved = std::pow (std::clamp (norm, 0.0, 1.0), 1.35);
        s.match.fitScore = (float) std::clamp (curved, 0.0, 1.0);
        result.push_back (s.match);
    }

    std::sort (result.begin(), result.end(), [] (const ChordMatch& a, const ChordMatch& b)
    {
        if (std::abs (a.fitScore - b.fitScore) > 1e-4f)
            return a.fitScore > b.fitScore;
        if (a.diatonicFit != b.diatonicFit)
            return a.diatonicFit > b.diatonicFit;
        return a.chord.root < b.chord.root;
    });

    return result;
}

std::vector<ChordMatch> selectBubblePalette (const std::vector<ChordMatch>& allMatches,
                                             int keyRoot,
                                             ScaleType scale,
                                             int maxBubbles)
{
    if (allMatches.empty() || maxBubbles <= 0)
        return {};

    // Group top candidates per scale root so the palette looks structured like Klimper
    // (columns by scale degree, rows from rich extensions down to triads), while keeping
    // the highest-fit chords prominent.
    auto ivs = scaleIntervals (scale);
    std::vector<int> degreeRoots;
    for (int iv : ivs)
        degreeRoots.push_back ((keyRoot + iv) % 12);

    std::vector<ChordMatch> picked;
    picked.reserve ((size_t) maxBubbles);

    // Up to 4 best chords per scale degree root (preferring varied qualities)
    std::array<int, 12> perRootCount {};
    const int maxPerRoot = std::max (3, (maxBubbles + (int) degreeRoots.size() - 1) / std::max (1, (int) degreeRoots.size()));

    for (const auto& m : allMatches)
    {
        if ((int) picked.size() >= maxBubbles) break;
        bool isScaleRoot = std::find (degreeRoots.begin(), degreeRoots.end(), m.chord.root) != degreeRoots.end();
        if (! isScaleRoot && m.fitScore < 0.72f) continue;
        if (perRootCount[(size_t) m.chord.root] >= maxPerRoot) continue;
        picked.push_back (m);
        perRootCount[(size_t) m.chord.root]++;
    }

    // Fill any remaining slots with overall highest scores
    for (const auto& m : allMatches)
    {
        if ((int) picked.size() >= maxBubbles) break;
        bool exists = std::any_of (picked.begin(), picked.end(), [&] (const ChordMatch& p) { return p.chord == m.chord; });
        if (! exists)
            picked.push_back (m);
    }

    // Sort by scale degree column, then by fitScore descending within each column
    auto degreeOrder = [&] (int root) -> int
    {
        auto it = std::find (degreeRoots.begin(), degreeRoots.end(), root);
        if (it != degreeRoots.end())
            return (int) std::distance (degreeRoots.begin(), it);
        return 12 + (((root - keyRoot) % 12 + 12) % 12);
    };

    std::sort (picked.begin(), picked.end(), [&] (const ChordMatch& a, const ChordMatch& b)
    {
        int da = degreeOrder (a.chord.root);
        int db = degreeOrder (b.chord.root);
        if (da != db) return da < db;
        return a.fitScore > b.fitScore;
    });

    return picked;
}

std::vector<int> voiceChord (const ChordSpec& chord,
                             int inversion,
                             const std::vector<int>& prevVoicing,
                             int targetCenterMidi)
{
    auto ivs = chordIntervals (chord.quality);
    if (ivs.empty()) return {};

    // Base voicing around targetCenterMidi
    int baseOctave = (targetCenterMidi / 12) * 12;
    int rootMidi = baseOctave + chord.root;
    while (rootMidi > targetCenterMidi) rootMidi -= 12;
    while (rootMidi < targetCenterMidi - 12) rootMidi += 12;

    std::vector<int> notes;
    notes.reserve (ivs.size());
    for (int iv : ivs)
        notes.push_back (rootMidi + iv);

    // Apply explicit inversion if requested
    int inv = ((inversion % (int) notes.size()) + (int) notes.size()) % (int) notes.size();
    for (int i = 0; i < inv; ++i)
    {
        notes[0] += 12;
        std::sort (notes.begin(), notes.end());
    }

    // If we have a previous voicing and inversion == 0 (auto voice-lead), pick the octave/inversion
    // that minimizes total voice movement while staying in a warm register [45..76].
    if (! prevVoicing.empty() && inversion == 0)
    {
        double prevMean = std::accumulate (prevVoicing.begin(), prevVoicing.end(), 0.0) / (double) prevVoicing.size();

        auto scoreCandidate = [&] (const std::vector<int>& cand) -> double
        {
            double cost = 0.0;
            for (int p : cand)
            {
                int minDist = 100;
                for (int q : prevVoicing)
                    minDist = std::min (minDist, std::abs (p - q));
                cost += minDist;
                if (p < 46) cost += (46 - p) * 2.5;
                if (p > 74) cost += (p - 74) * 2.5;
            }
            double candMean = std::accumulate (cand.begin(), cand.end(), 0.0) / (double) cand.size();
            cost += std::abs (candMean - prevMean) * 0.6;
            return cost;
        };

        std::vector<int> best = notes;
        double bestCost = scoreCandidate (notes);

        for (int shift = -1; shift <= 1; ++shift)
        {
            std::vector<int> base;
            for (int iv : ivs)
                base.push_back (rootMidi + shift * 12 + iv);

            for (size_t k = 0; k < base.size(); ++k)
            {
                std::vector<int> cand = base;
                for (size_t j = 0; j < k; ++j)
                {
                    cand[0] += 12;
                    std::sort (cand.begin(), cand.end());
                }
                double c = scoreCandidate (cand);
                if (c < bestCost)
                {
                    bestCost = c;
                    best = cand;
                }
            }
        }
        notes = best;
    }

    std::sort (notes.begin(), notes.end());
    return notes;
}

} // namespace tw
