#pragma once
#include "MusicTheory.h"
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace tw
{

enum class VoicePreset : int
{
    WarmEPiano = 0,
    Pluck,
    WarmSubBass,
    SmoothLead,
    Count
};

const char* voicePresetName (VoicePreset p);

struct MidiNote
{
    int id = 0;
    int pitch = 60;
    double startBeat = 0.0;
    double lengthBeats = 0.5;
    int velocity = 96;
};

struct ChordSlot
{
    double startBeat = 0.0;
    double lengthBeats = 4.0;
    ChordSpec chord;
    int inversion = 0;
};

struct Track
{
    int id = 0;
    std::string name;
    uint32_t colourARGB = 0xff2dd4bf;
    bool muted = false;
    bool solo = false;
    float volume = 0.85f;
    VoicePreset preset = VoicePreset::WarmEPiano;
    bool isChordTrack = false;
    std::vector<MidiNote> notes;
};

// How the Chords track plays the chord row
enum class ChordStyle : int { Hold = 0, Stabs, Pump, TwoStep, Arp, Count };
const char* chordStyleName (ChordStyle s);

// One-click bass lines generated from the chord row
enum class BassStyle : int { Root = 0, Offbeat, Rolling, Octave, Count };
const char* bassStyleName (BassStyle s);

// Melody ("hook") generator styles
enum class HookStyle : int { Groove = 0, Garage, Anthem, Bounce, Count };
const char* hookStyleName (HookStyle s);

// Chord voicing and colour (how rich the chords are)
enum class Voicing : int { Close = 0, Wide, High, Low, Count };
const char* voicingName (Voicing v);
enum class ChordColor : int { Simple = 0, Sevenths, Ninths, Lush, Count };
const char* chordColorName (ChordColor c);

// Starter progressions (scale degrees, work in any key)
int numProgressionIdeas();
const char* progressionIdeaName (int idx);

struct ProjectModel
{
    int keyRoot = 9; // A
    ScaleType scaleType = ScaleType::NaturalMinor;
    ChordStyle chordStyle = ChordStyle::Hold;
    Voicing voicing = Voicing::Close;
    bool lockToKey = true;
    double swing = 0.5;          // 0.5 = straight, 0.58 = UK garage, 0.66 = full shuffle (Linn/MPC convention)
    int bassStyle = -1;          // last generated bass style
    bool bassFollow = false;     // regenerate the bass whenever the chords change
    double bpm = 124.0;
    int numBars = 4; // 4 or 8
    double quantizeBeats = 0.25; // 1/16th default
    bool syncToHost = true;
    bool builtInSound = true;
    float masterVolume = 0.85f;
    int activeTrackIndex = 1; // Ostinato selected by default
    int nextNoteId = 1;
    int nextTrackId = 1;

    std::vector<ChordSlot> progression;
    std::vector<Track> tracks;

    ProjectModel();

    void loadBlank();            // what a new instance opens with
    void loadDefaultStarter();   // the Demo button
    void clearProject();

    // premium helpers
    ChordSpec diatonicChord (int degree, bool rich = true) const;   // degree 0..6 in the current key
    void applyProgressionIdea (int idx);
    void generateBass (BassStyle style);
    int bassTrackIndex() const;
    int chordTrackIndex() const;
    void randomProgression (uint32_t seed);                // functional-harmony Markov chain
    void recolorChords (ChordColor color);
    void generateHook (HookStyle style, uint32_t seed);    // writes the active (non-chord) track
    bool detectKey();                                      // Krumhansl-Kessler key finding over all notes
    std::vector<float> tensionPerBar() const;              // 0 = at rest .. 1 = tense
    double swingBeat (double beat) const;                  // where a straight beat lands with swing
    void applyGroove();                                    // swing every note (playback / export copies only)
    int snapToScale (int midiPitch) const;                // nearest in-key pitch
    int stepInScale (int midiPitch, int steps) const;     // move by scale steps

    double totalBeats() const noexcept { return (double) numBars * 4.0; }
    void setNumBars (int bars);

    int addTrack (const std::string& name, uint32_t colourARGB, VoicePreset preset, bool isChord = false);
    Track* activeTrack();
    const Track* activeTrack() const;

    std::optional<ChordSlot> chordAtBeat (double beat) const;
    void setChordAtBar (int barIndex, const ChordSpec& chord, int inversion = 0);
    void removeChordAtBar (int barIndex);
    void setChordInversionAtBar (int barIndex, int inversion);

    // Regenerates the Chords track notes from progression with smooth voice-leading
    void rebuildChordsTrack();

    int addNote (int trackIndex, int pitch, double startBeat, double lengthBeats, int velocity = 96);
    void removeNoteById (int trackIndex, int noteId);
    void transposeNotes (int trackIndex, const std::vector<int>& noteIds, int semitones);

    bool isTrackAudible (int trackIndex) const;
    std::vector<WeightedPitch> collectNotesForMatching (int trackIndex, const std::vector<int>& selectedNoteIds) const;
};

} // namespace tw
