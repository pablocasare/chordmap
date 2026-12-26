#pragma once
#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace tw
{

enum class ScaleType : int
{
    Major = 0,
    NaturalMinor,
    Dorian,
    Phrygian,
    Lydian,
    Mixolydian,
    HarmonicMinor,
    MelodicMinor,
    MinorPentatonic,
    Count
};

enum class ChordQuality : int
{
    Major = 0,
    Minor,
    Maj7,
    Min7,
    Dom7,
    Add9,
    MinAdd9,
    Maj9,
    Min9,
    Sixth,
    Min6,
    Sus2,
    Sus4,
    Dim,
    Min7b5,
    Count
};

enum class ChordCategory : int
{
    Major = 0,
    Minor,
    DominantExtended
};

struct ChordSpec
{
    int root = 0; // 0 = C .. 11 = B
    ChordQuality quality = ChordQuality::Major;

    bool operator== (const ChordSpec& o) const noexcept
    {
        return root == o.root && quality == o.quality;
    }
    bool operator!= (const ChordSpec& o) const noexcept { return ! (*this == o); }
};

struct WeightedPitch
{
    int midiPitch = 60;
    double durationBeats = 0.5;
};

struct ChordMatch
{
    ChordSpec chord;
    float fitScore = 0.0f;       // normalized [0.0, 1.0]
    float overlapRatio = 0.0f;   // weighted chord-tone overlap [0.0, 1.0]
    float diatonicFit = 0.0f;    // fraction of chord tones in project scale [0.0, 1.0]
    float clashPenalty = 0.0f;   // minor-2nd / dissonance friction [0.0, 1.0]
    ChordCategory category = ChordCategory::Major;
};

const char* pitchClassName (int pc, bool preferFlats = false);
std::string midiNoteName (int midiPitch, bool preferFlats = false);
const char* scaleName (ScaleType s);
const char* chordQualitySuffix (ChordQuality q);
std::string chordDisplayName (const ChordSpec& c, bool preferFlats = false);

std::vector<int> scaleIntervals (ScaleType s);
std::vector<int> chordIntervals (ChordQuality q);
ChordCategory chordCategory (ChordQuality q);

bool isPitchInScale (int midiPitch, int keyRoot, ScaleType scale);
bool isPitchInChord (int midiPitch, const ChordSpec& chord);
bool isPitchChordRoot (int midiPitch, const ChordSpec& chord);

// Scores all 12 * 15 = 180 candidate chords against the input notes and project key/scale.
// Returns sorted descending by fitScore.
std::vector<ChordMatch> findMatchingChords (const std::vector<WeightedPitch>& notes,
                                            int keyRoot,
                                            ScaleType scale);

// Selects a balanced bubble palette (default up to 24 chords) organized musically
// while preserving proportional fitScore sizing.
std::vector<ChordMatch> selectBubblePalette (const std::vector<ChordMatch>& allMatches,
                                             int keyRoot,
                                             ScaleType scale,
                                             int maxBubbles = 24);

// Generates smooth voice-led MIDI pitches for a single chord given an optional previous voicing.
std::vector<int> voiceChord (const ChordSpec& chord,
                             int inversion = 0,
                             const std::vector<int>& prevVoicing = {},
                             int targetCenterMidi = 57);

} // namespace tw
