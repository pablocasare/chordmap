#include "ProjectModel.h"
#include <algorithm>
#include <cmath>

namespace tw
{

const char* voicePresetName (VoicePreset p)
{
    switch (p)
    {
        case VoicePreset::WarmEPiano:  return "Warm E-Piano";
        case VoicePreset::Pluck:       return "Pluck";
        case VoicePreset::WarmSubBass: return "Warm Sub Bass";
        case VoicePreset::SmoothLead:  return "Smooth Lead";
        default:                       return "Warm E-Piano";
    }
}

ProjectModel::ProjectModel()
{
    loadDefaultStarter();
}

void ProjectModel::loadDefaultStarter()
{
    keyRoot = 0; // C
    scaleType = ScaleType::Lydian;
    bpm = 124.0;
    numBars = 4;
    quantizeBeats = 0.25;
    nextNoteId = 1;
    nextTrackId = 1;

    tracks.clear();
    progression.clear();

    // 4 default tracks matching the Klimper / TokenWise electronic workflow
    addTrack ("Chords",   0xff2dd4bf, VoicePreset::WarmEPiano,  true);  // Teal
    addTrack ("Ostinato", 0xff38bdf8, VoicePreset::Pluck,       false); // Sky blue
    addTrack ("Bass",     0xffa78bfa, VoicePreset::WarmSubBass, false); // Purple
    addTrack ("Lead",     0xfff472b6, VoicePreset::SmoothLead,  false); // Pink

    tracks[0].volume = 0.78f;
    tracks[1].volume = 0.85f;
    tracks[2].volume = 0.82f;
    tracks[3].volume = 0.76f;

    // Tasteful C Lydian 4-bar house/electronic progression: Cadd9 | Dadd9 | Emadd9 | Gadd9
    progression.push_back ({ 0.0,  4.0, { 0, ChordQuality::Add9 },    0 }); // Cadd9
    progression.push_back ({ 4.0,  4.0, { 2, ChordQuality::Add9 },    0 }); // Dadd9
    progression.push_back ({ 8.0,  4.0, { 4, ChordQuality::MinAdd9 }, 0 }); // Emadd9
    progression.push_back ({ 12.0, 4.0, { 7, ChordQuality::Add9 },    0 }); // Gadd9

    rebuildChordsTrack();

    // Ostinato (Track 1): infectious 3-note syncopated motif (E4=64, G4=67, B4=71 / D5=74)
    // Repeating 1-bar rhythmic cell across all 4 bars so "Find Matching Chords" immediately shines!
    for (int bar = 0; bar < 4; ++bar)
    {
        double b = bar * 4.0;
        addNote (1, 67, b + 0.00, 0.50, 96);  // G4
        addNote (1, 71, b + 0.75, 0.50, 92);  // B4
        addNote (1, 74, b + 1.50, 0.50, 100); // D5
        addNote (1, 71, b + 2.25, 0.50, 88);  // B4
        addNote (1, 67, b + 3.00, 0.50, 92);  // G4
        addNote (1, 64, b + 3.50, 0.50, 86);  // E4
    }

    // Bass (Track 2): warm controlled house bass following roots C2, D2, E2, G2
    const int bassRoots[4] = { 36, 38, 40, 43 };
    for (int bar = 0; bar < 4; ++bar)
    {
        double b = bar * 4.0;
        int r = bassRoots[bar];
        addNote (2, r,      b + 0.00, 0.75, 104);
        addNote (2, r,      b + 1.50, 0.75, 96);
        addNote (2, r + 7,  b + 2.50, 0.50, 86);
        addNote (2, r,      b + 3.25, 0.50, 94);
    }

    // Lead (Track 3): tasteful sparse melody sitting above the ostinato
    addNote (3, 76, 0.50,  1.25, 90);  // E5
    addNote (3, 74, 2.00,  0.75, 86);  // D5
    addNote (3, 78, 4.50,  1.50, 92);  // F#5 (Lydian #4 color!)
    addNote (3, 76, 6.50,  1.00, 88);  // E5
    addNote (3, 79, 8.50,  1.50, 94);  // G5
    addNote (3, 78, 10.50, 1.00, 86);  // F#5
    addNote (3, 74, 12.50, 1.75, 90);  // D5
    addNote (3, 71, 14.50, 1.25, 84);  // B4

    activeTrackIndex = 1; // Ostinato active so user sees the motif + harmony lanes immediately
}

void ProjectModel::clearProject()
{
    progression.clear();
    for (auto& t : tracks)
        t.notes.clear();
}

void ProjectModel::setNumBars (int bars)
{
    numBars = (bars >= 8) ? 8 : 4;
    double maxB = totalBeats();
    progression.erase (std::remove_if (progression.begin(), progression.end(),
                                       [maxB] (const ChordSlot& c) { return c.startBeat >= maxB; }),
                       progression.end());
    for (auto& t : tracks)
    {
        t.notes.erase (std::remove_if (t.notes.begin(), t.notes.end(),
                                       [maxB] (const MidiNote& n) { return n.startBeat >= maxB; }),
                       t.notes.end());
    }
}

int ProjectModel::addTrack (const std::string& name, uint32_t colourARGB, VoicePreset preset, bool isChord)
{
    Track t;
    t.id = nextTrackId++;
    t.name = name;
    t.colourARGB = colourARGB;
    t.preset = preset;
    t.isChordTrack = isChord;
    tracks.push_back (std::move (t));
    return (int) tracks.size() - 1;
}

Track* ProjectModel::activeTrack()
{
    if (activeTrackIndex >= 0 && activeTrackIndex < (int) tracks.size())
        return &tracks[(size_t) activeTrackIndex];
    return nullptr;
}

const Track* ProjectModel::activeTrack() const
{
    if (activeTrackIndex >= 0 && activeTrackIndex < (int) tracks.size())
        return &tracks[(size_t) activeTrackIndex];
    return nullptr;
}

std::optional<ChordSlot> ProjectModel::chordAtBeat (double beat) const
{
    for (const auto& c : progression)
    {
        if (beat >= c.startBeat - 1e-6 && beat < c.startBeat + c.lengthBeats - 1e-6)
            return c;
    }
    return std::nullopt;
}

void ProjectModel::setChordAtBar (int barIndex, const ChordSpec& chord, int inversion)
{
    if (barIndex < 0 || barIndex >= numBars) return;
    double startB = (double) barIndex * 4.0;
    for (auto& c : progression)
    {
        if (std::abs (c.startBeat - startB) < 0.01)
        {
            c.chord = chord;
            c.inversion = inversion;
            rebuildChordsTrack();
            return;
        }
    }
    progression.push_back ({ startB, 4.0, chord, inversion });
    std::sort (progression.begin(), progression.end(), [] (const ChordSlot& a, const ChordSlot& b)
    {
        return a.startBeat < b.startBeat;
    });
    rebuildChordsTrack();
}

void ProjectModel::removeChordAtBar (int barIndex)
{
    double startB = (double) barIndex * 4.0;
    progression.erase (std::remove_if (progression.begin(), progression.end(),
                                       [startB] (const ChordSlot& c) { return std::abs (c.startBeat - startB) < 0.01; }),
                       progression.end());
    rebuildChordsTrack();
}

void ProjectModel::setChordInversionAtBar (int barIndex, int inversion)
{
    double startB = (double) barIndex * 4.0;
    for (auto& c : progression)
    {
        if (std::abs (c.startBeat - startB) < 0.01)
        {
            c.inversion = inversion;
            rebuildChordsTrack();
            return;
        }
    }
}

void ProjectModel::rebuildChordsTrack()
{
    Track* chordTrack = nullptr;
    for (auto& t : tracks)
    {
        if (t.isChordTrack)
        {
            chordTrack = &t;
            break;
        }
    }
    if (! chordTrack) return;

    chordTrack->notes.clear();
    std::vector<int> prevVoicing;

    for (const auto& slot : progression)
    {
        auto pitches = voiceChord (slot.chord, slot.inversion, prevVoicing, 57);
        for (int p : pitches)
        {
            MidiNote n;
            n.id = nextNoteId++;
            n.pitch = p;
            n.startBeat = slot.startBeat;
            n.lengthBeats = std::max (0.25, slot.lengthBeats - 0.125);
            n.velocity = 84;
            chordTrack->notes.push_back (n);
        }
        prevVoicing = pitches;
    }
}

int ProjectModel::addNote (int trackIndex, int pitch, double startBeat, double lengthBeats, int velocity)
{
    if (trackIndex < 0 || trackIndex >= (int) tracks.size()) return -1;
    MidiNote n;
    n.id = nextNoteId++;
    n.pitch = std::clamp (pitch, 24, 96);
    n.startBeat = std::clamp (startBeat, 0.0, totalBeats() - 0.0625);
    n.lengthBeats = std::clamp (lengthBeats, 0.0625, totalBeats() - n.startBeat);
    n.velocity = std::clamp (velocity, 1, 127);
    tracks[(size_t) trackIndex].notes.push_back (n);
    return n.id;
}

void ProjectModel::removeNoteById (int trackIndex, int noteId)
{
    if (trackIndex < 0 || trackIndex >= (int) tracks.size()) return;
    auto& ns = tracks[(size_t) trackIndex].notes;
    ns.erase (std::remove_if (ns.begin(), ns.end(), [noteId] (const MidiNote& n) { return n.id == noteId; }), ns.end());
}

void ProjectModel::transposeNotes (int trackIndex, const std::vector<int>& noteIds, int semitones)
{
    if (trackIndex < 0 || trackIndex >= (int) tracks.size()) return;
    auto& ns = tracks[(size_t) trackIndex].notes;
    bool all = noteIds.empty();
    for (auto& n : ns)
    {
        if (all || std::find (noteIds.begin(), noteIds.end(), n.id) != noteIds.end())
            n.pitch = std::clamp (n.pitch + semitones, 24, 96);
    }
}

bool ProjectModel::isTrackAudible (int trackIndex) const
{
    if (trackIndex < 0 || trackIndex >= (int) tracks.size()) return false;
    bool anySolo = false;
    for (const auto& t : tracks)
        if (t.solo) { anySolo = true; break; }
    const auto& tr = tracks[(size_t) trackIndex];
    if (anySolo) return tr.solo && ! tr.muted;
    return ! tr.muted;
}

std::vector<WeightedPitch> ProjectModel::collectNotesForMatching (int trackIndex,
                                                                  const std::vector<int>& selectedNoteIds) const
{
    std::vector<WeightedPitch> out;
    if (trackIndex < 0 || trackIndex >= (int) tracks.size()) return out;
    const auto& ns = tracks[(size_t) trackIndex].notes;
    bool useSelection = ! selectedNoteIds.empty();

    for (const auto& n : ns)
    {
        if (! useSelection || std::find (selectedNoteIds.begin(), selectedNoteIds.end(), n.id) != selectedNoteIds.end())
            out.push_back ({ n.pitch, n.lengthBeats });
    }
    return out;
}

} // namespace tw
