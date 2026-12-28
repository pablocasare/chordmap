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

const char* chordStyleName (ChordStyle s)
{
    switch (s)
    {
        case ChordStyle::Hold:    return "Hold";
        case ChordStyle::Stabs:   return "Stabs";
        case ChordStyle::Pump:    return "Pump";
        case ChordStyle::TwoStep: return "2-Step";
        case ChordStyle::Arp:     return "Arp";
        default:                  return "Hold";
    }
}

const char* bassStyleName (BassStyle s)
{
    switch (s)
    {
        case BassStyle::Root:    return "Root";
        case BassStyle::Offbeat: return "Offbeat";
        case BassStyle::Rolling: return "Rolling";
        case BassStyle::Octave:  return "Octave";
        default:                 return "Root";
    }
}

namespace
{
struct Idea { const char* name; int deg[4]; };
const Idea ideas[] = {
    { "Deep",    { 0, 5, 2, 6 } },   // i  VI  III VII
    { "Rolling", { 0, 3, 0, 6 } },   // i  iv  i   VII
    { "Garage",  { 3, 6, 0, 5 } },   // iv VII i   VI
    { "Lift",    { 5, 6, 0, 0 } },   // VI VII i   i
    { "Moody",   { 0, 6, 5, 4 } },   // i  VII VI  v
    { "Hypno",   { 0, 0, 5, 5 } },   // i  i   VI  VI
};
}

int numProgressionIdeas() { return (int) (sizeof (ideas) / sizeof (ideas[0])); }
const char* progressionIdeaName (int idx) { return ideas[std::clamp (idx, 0, numProgressionIdeas() - 1)].name; }

ProjectModel::ProjectModel()
{
    loadBlank();
}

void ProjectModel::loadBlank()
{
    keyRoot = 9;                       // A minor: dark, works for tech house and garage
    scaleType = ScaleType::NaturalMinor;
    chordStyle = ChordStyle::Hold;
    lockToKey = true;
    bpm = 124.0;
    numBars = 4;
    quantizeBeats = 0.25;
    nextNoteId = 1;
    nextTrackId = 1;
    tracks.clear();
    progression.clear();
    addTrack ("Chords", 0xffd4ff3a, VoicePreset::WarmEPiano,  true);
    addTrack ("Melody", 0xff5cc8ff, VoicePreset::Pluck,       false);
    addTrack ("Bass",   0xff9b8cff, VoicePreset::WarmSubBass, false);
    tracks[0].volume = 0.78f;
    tracks[1].volume = 0.85f;
    tracks[2].volume = 0.82f;
    activeTrackIndex = 1;
}

int ProjectModel::chordTrackIndex() const
{
    for (int i = 0; i < (int) tracks.size(); ++i) if (tracks[(size_t) i].isChordTrack) return i;
    return -1;
}

int ProjectModel::bassTrackIndex() const
{
    for (int i = 0; i < (int) tracks.size(); ++i) if (tracks[(size_t) i].preset == VoicePreset::WarmSubBass) return i;
    return -1;
}

ChordSpec ProjectModel::diatonicChord (int degree, bool rich) const
{
    auto iv = scaleIntervals (scaleType);
    if (iv.size() < 7) iv = scaleIntervals (ScaleType::NaturalMinor);   // pentatonic: borrow natural minor
    const int n = (int) iv.size();
    degree = ((degree % n) + n) % n;
    auto at = [&] (int k) { int o = (degree + k) / n; return iv[(size_t) ((degree + k) % n)] + 12 * o - iv[(size_t) degree]; };
    const int third = at (2), fifth = at (4), seventh = at (6);
    ChordSpec c;
    c.root = (keyRoot + iv[(size_t) degree]) % 12;
    if (third == 3 && fifth == 6)       c.quality = ChordQuality::Min7b5;
    else if (third == 3)                c.quality = rich ? (seventh == 10 ? ChordQuality::Min9 : ChordQuality::MinAdd9) : ChordQuality::Minor;
    else if (seventh == 10)             c.quality = rich ? ChordQuality::Dom7 : ChordQuality::Major;
    else                                c.quality = rich ? ChordQuality::Maj9 : ChordQuality::Major;
    return c;
}

void ProjectModel::applyProgressionIdea (int idx)
{
    const auto& idea = ideas[std::clamp (idx, 0, numProgressionIdeas() - 1)];
    progression.clear();
    for (int bar = 0; bar < numBars; ++bar)
        progression.push_back ({ bar * 4.0, 4.0, diatonicChord (idea.deg[bar % 4]), 0 });
    rebuildChordsTrack();
}

void ProjectModel::generateBass (BassStyle style)
{
    const int bi = bassTrackIndex();
    if (bi < 0) return;
    auto& notes = tracks[(size_t) bi].notes;
    notes.clear();
    for (const auto& slot : progression)
    {
        int root = 36 + slot.chord.root;          // C2..B2
        if (root > 43) root -= 12;                // keep it low: G1..G2
        const double b = slot.startBeat;
        auto add = [&] (int p, double s, double l, int v) { if (s < slot.startBeat + slot.lengthBeats - 1e-6) addNote (bi, p, b + s, l, v); };
        switch (style)
        {
            case BassStyle::Root:
                add (root, 0.0, slot.lengthBeats - 0.25, 100);
                break;
            case BassStyle::Offbeat:              // classic tech house: bass on the "and"
                for (int beat = 0; beat < 4; ++beat) add (root, beat + 0.5, 0.375, beat % 2 ? 92 : 104);
                break;
            case BassStyle::Rolling:              // 16ths that skip the kick
                for (int beat = 0; beat < 4; ++beat)
                    for (int s = 1; s < 4; ++s) add (root, beat + s * 0.25, 0.2, s == 2 ? 104 : 86);
                break;
            case BassStyle::Octave:
                for (int e8 = 0; e8 < 8; ++e8) add (root + (e8 % 2 ? 12 : 0), e8 * 0.5, 0.4, e8 % 2 ? 90 : 104);
                break;
            default: break;
        }
    }
}

int ProjectModel::snapToScale (int p) const
{
    if (isPitchInScale (p, keyRoot, scaleType)) return p;
    for (int d = 1; d <= 6; ++d)
    {
        if (isPitchInScale (p - d, keyRoot, scaleType)) return p - d;
        if (isPitchInScale (p + d, keyRoot, scaleType)) return p + d;
    }
    return p;
}

int ProjectModel::stepInScale (int p, int steps) const
{
    p = snapToScale (p);
    const int dir = steps > 0 ? 1 : -1;
    for (int k = 0; k < std::abs (steps); ++k)
    {
        do { p += dir; } while (p > 0 && p < 127 && ! isPitchInScale (p, keyRoot, scaleType));
    }
    return std::clamp (p, 24, 96);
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
    addTrack ("Chords",   0xffd4ff3a, VoicePreset::WarmEPiano,  true);
    addTrack ("Melody",   0xff5cc8ff, VoicePreset::Pluck,       false);
    addTrack ("Bass",     0xff9b8cff, VoicePreset::WarmSubBass, false);
    addTrack ("Lead",     0xffff6b9a, VoicePreset::SmoothLead,  false);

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
        auto hit = [&] (int p, double s, double l, int v)
        {
            if (s >= slot.lengthBeats - 1e-6) return;
            MidiNote n;
            n.id = nextNoteId++;
            n.pitch = p;
            n.startBeat = slot.startBeat + s;
            n.lengthBeats = std::min (l, slot.lengthBeats - s);
            n.velocity = v;
            chordTrack->notes.push_back (n);
        };
        auto all = [&] (double s, double l, int v) { for (int p : pitches) hit (p, s, l, v); };
        switch (chordStyle)
        {
            case ChordStyle::Stabs:     // offbeat stabs, tech house
                for (int beat = 0; beat < 4; ++beat) all (beat + 0.5, 0.25, 92);
                break;
            case ChordStyle::Pump:      // 8ths, ducking feel
                for (int e8 = 0; e8 < 8; ++e8) all (e8 * 0.5 + 0.0625, 0.3125, e8 % 2 ? 90 : 74);
                break;
            case ChordStyle::TwoStep:   // UK garage skip
            {
                const double pos[] = { 0.0, 0.75, 1.5, 2.5, 3.25 };
                for (double t : pos) all (t, 0.375, 88);
                break;
            }
            case ChordStyle::Arp:       // up arpeggio in 16ths
            {
                if (pitches.empty()) break;
                for (int k = 0; k < 16; ++k) hit (pitches[(size_t) (k % (int) pitches.size())], k * 0.25, 0.22, k % 4 == 0 ? 96 : 80);
                break;
            }
            default:
                all (0.0, std::max (0.25, slot.lengthBeats - 0.125), 84);
                break;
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
