#include "ProjectModel.h"
#include <algorithm>
#include <cmath>
#include <random>

static inline int juce_clamp_int (int v, int a, int b) { return v < a ? a : (v > b ? b : v); }
static inline double juce_clamp_double (double v, double a, double b) { return v < a ? a : (v > b ? b : v); }
#include <array>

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

const char* hookStyleName (HookStyle s)
{
    switch (s)
    {
        case HookStyle::Groove: return "Groove";
        case HookStyle::Garage: return "Garage";
        case HookStyle::Anthem: return "Anthem";
        case HookStyle::Bounce: return "Bounce";
        default:                return "Groove";
    }
}

const char* voicingName (Voicing v)
{
    switch (v)
    {
        case Voicing::Close: return "Close";
        case Voicing::Wide:  return "Wide";
        case Voicing::High:  return "High";
        case Voicing::Low:   return "Low";
        default:             return "Close";
    }
}

const char* chordColorName (ChordColor c)
{
    switch (c)
    {
        case ChordColor::Simple:   return "Simple";
        case ChordColor::Sevenths: return "7ths";
        case ChordColor::Ninths:   return "add9";
        case ChordColor::Lush:     return "Lush 9ths";
        default:                   return "Simple";
    }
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
    voicing = Voicing::Close;
    lockToKey = true;
    swing = 0.5;
    bassStyle = -1;
    bassFollow = false;
    bpm = 124.0;
    numBars = 4;
    quantizeBeats = 0.25;
    nextNoteId = 1;
    nextTrackId = 1;
    tracks.clear();
    progression.clear();
    addTrack ("Chords", 0xff7fd8be, VoicePreset::WarmEPiano,  true);
    addTrack ("Melody", 0xff7fb8e8, VoicePreset::Pluck,       false);
    addTrack ("Bass",   0xffa99bea, VoicePreset::WarmSubBass, false);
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
    bassStyle = (int) style;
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

// ---------------------------------------------------------------------------
// Progression generator: a first-order Markov chain over scale degrees, weighted
// the way minor-key club music actually moves (i, VI, iv, VII, III dominate; v and
// ii(dim) are colour). Works for major keys too (I, vi, IV ... by the same degrees).
// ---------------------------------------------------------------------------
void ProjectModel::randomProgression (uint32_t seed)
{
    std::mt19937 rng (seed);
    static const float T[7][7] = {
        //  i     ii    III   iv    v     VI    VII
        { 0.00f, 0.03f, 0.10f, 0.25f, 0.07f, 0.30f, 0.25f },   // from i
        { 0.40f, 0.00f, 0.05f, 0.05f, 0.40f, 0.05f, 0.05f },   // from ii
        { 0.15f, 0.00f, 0.00f, 0.20f, 0.05f, 0.25f, 0.35f },   // from III
        { 0.30f, 0.02f, 0.08f, 0.00f, 0.15f, 0.20f, 0.25f },   // from iv
        { 0.45f, 0.00f, 0.05f, 0.20f, 0.00f, 0.25f, 0.05f },   // from v
        { 0.20f, 0.02f, 0.23f, 0.25f, 0.05f, 0.00f, 0.25f },   // from VI
        { 0.40f, 0.00f, 0.20f, 0.15f, 0.00f, 0.25f, 0.00f },   // from VII
    };
    std::uniform_real_distribution<float> u (0.0f, 1.0f);
    int deg = u (rng) < 0.8f ? 0 : 5;     // usually start home, sometimes on VI for a lift
    std::vector<int> degs;
    for (int bar = 0; bar < std::min (numBars, 4); ++bar)
    {
        degs.push_back (deg);
        float r = u (rng), acc = 0.0f;
        int next = 0;
        for (int k = 0; k < 7; ++k) { acc += T[deg][k]; if (r <= acc) { next = k; break; } }
        if (bar == 2 && next == 0) next = 6;     // keep bar 4 off the tonic so the loop pulls back to bar 1
        deg = next;
    }
    progression.clear();
    for (int bar = 0; bar < numBars; ++bar)
    {
        int d = degs[(size_t) (bar % (int) degs.size())];
        if (numBars == 8 && bar == 7 && d == 0) d = 6;
        progression.push_back ({ bar * 4.0, 4.0, diatonicChord (d), 0 });
    }
    rebuildChordsTrack();
}

void ProjectModel::recolorChords (ChordColor color)
{
    for (auto& c : progression)
    {
        auto q = c.chord.quality;
        const bool sus = q == ChordQuality::Sus2 || q == ChordQuality::Sus4;
        if (sus) continue;
        const bool dim = q == ChordQuality::Dim || q == ChordQuality::Min7b5;
        const bool minor = q == ChordQuality::Minor || q == ChordQuality::Min7 || q == ChordQuality::MinAdd9
                        || q == ChordQuality::Min9 || q == ChordQuality::Min6;
        const bool dom = q == ChordQuality::Dom7;
        if (dim) { c.chord.quality = color == ChordColor::Simple ? ChordQuality::Dim : ChordQuality::Min7b5; continue; }
        switch (color)
        {
            case ChordColor::Simple:   q = minor ? ChordQuality::Minor : ChordQuality::Major; break;
            case ChordColor::Sevenths: q = minor ? ChordQuality::Min7 : (dom ? ChordQuality::Dom7 : ChordQuality::Maj7); break;
            case ChordColor::Ninths:   q = minor ? ChordQuality::MinAdd9 : (dom ? ChordQuality::Dom7 : ChordQuality::Add9); break;
            case ChordColor::Lush:     q = minor ? ChordQuality::Min9 : (dom ? ChordQuality::Dom7 : ChordQuality::Maj9); break;
            default: break;
        }
        c.chord.quality = q;
    }
    rebuildChordsTrack();
}

// ---------------------------------------------------------------------------
// Hook generator. Rule-based, in the spirit of motif-driven expert systems
// (e.g. MeloForm, Computoser): a 1-bar motif whose strong-beat notes are chord
// tones and whose weak-beat notes move by step through the scale, repeated over
// an A A' B A'' form with each repeat re-fitted to the bar's chord, ending on the
// root. Rhythms are genre templates on a 16th grid.
// ---------------------------------------------------------------------------
void ProjectModel::generateHook (HookStyle style, uint32_t seed)
{
    Track* tr = activeTrack();
    if (tr == nullptr || tr->isChordTrack) return;
    const int ti = activeTrackIndex;
    std::mt19937 rng (seed);
    auto chance = [&] (float p) { return std::uniform_real_distribution<float> (0.0f, 1.0f) (rng) < p; };
    auto pick = [&] (int n) { return std::uniform_int_distribution<int> (0, std::max (0, n - 1)) (rng); };

    // rhythm templates: {step, lengthSteps}
    using Pat = std::vector<std::pair<int, int>>;
    static const Pat groove[] = { { {0,2},{3,1},{6,2},{10,1},{12,3} }, { {0,1},{2,2},{6,1},{8,2},{11,1},{14,2} }, { {2,2},{6,1},{8,3},{13,1},{14,2} } };
    static const Pat garage[] = { { {0,1},{3,2},{7,1},{10,2},{14,1} }, { {0,2},{3,1},{6,1},{10,3},{13,1} }, { {1,1},{3,2},{8,1},{11,2},{14,2} } };
    static const Pat anthem[] = { { {0,4},{6,2},{8,6},{14,2} }, { {0,6},{8,4},{12,4} }, { {0,3},{4,4},{10,6} } };
    static const Pat bounce[] = { { {2,1},{6,1},{10,1},{14,1} }, { {0,1},{2,1},{6,1},{8,1},{10,1},{14,1} }, { {2,2},{6,1},{10,2},{12,1},{14,1} } };
    const Pat* set = style == HookStyle::Garage ? garage : style == HookStyle::Anthem ? anthem : style == HookStyle::Bounce ? bounce : groove;
    const Pat rhythmA = set[pick (3)];
    const Pat rhythmB = set[pick (3)];

    const int lo = tr->preset == VoicePreset::WarmSubBass ? 36 : (tr->preset == VoicePreset::SmoothLead ? 67 : 62);
    const int hi = lo + 15;

    auto chordAt = [&] (int bar) -> ChordSpec
    {
        if (auto c = chordAtBeat (bar * 4.0 + 0.01)) return c->chord;
        return diatonicChord (0, false);
    };
    auto nearestChordTone = [&] (int p, const ChordSpec& c)
    {
        for (int d = 0; d <= 6; ++d)
        {
            if (isPitchInChord (p - d, c) && isPitchInScale (p - d, keyRoot, scaleType) && p - d >= lo) return p - d;
            if (isPitchInChord (p + d, c) && isPitchInScale (p + d, keyRoot, scaleType) && p + d <= hi) return p + d;
        }
        return snapToScale (p);
    };

    // build a motif as scale-step offsets from a chord-tone anchor
    auto makeMotif = [&] (const Pat& rh)
    {
        std::vector<int> contour;
        int pos = 0;
        const bool arch = chance (0.6f);
        for (size_t k = 0; k < rh.size(); ++k)
        {
            if (k > 0)
            {
                int step = chance (0.7f) ? 1 : 2;                     // mostly stepwise, some leaps of a third
                const bool up = arch ? (k < rh.size() / 2 + 1) : chance (0.5f);
                pos += up ? step : -step;
                if (chance (0.15f)) pos -= up ? 2 * step : -2 * step; // occasional turn
            }
            contour.push_back (juce_clamp_int (pos, -5, 6));
        }
        return contour;
    };

    const auto motifA = makeMotif (rhythmA);
    const auto motifB = makeMotif (rhythmB);
    const int anchor0 = nearestChordTone ((lo + hi) / 2, chordAt (0));

    tr->notes.clear();
    for (int bar = 0; bar < numBars; ++bar)
    {
        const int phrasePos = bar % 4;                 // A A' B A''
        const bool useB = phrasePos == 2;
        const auto& rh = useB ? rhythmB : rhythmA;
        const auto& mot = useB ? motifB : motifA;
        const ChordSpec c = chordAt (bar);
        const int anchor = nearestChordTone (anchor0 + (useB ? 2 : 0), c);
        const bool last = bar == numBars - 1 || phrasePos == 3;

        for (size_t k = 0; k < rh.size(); ++k)
        {
            const int step = rh[k].first;
            int p = stepInScale (anchor, mot[k]);
            const bool strong = step % 4 == 0;
            if (strong) p = nearestChordTone (p, c);                          // strong beats: chord tones
            if (last && k == rh.size() - 1)                                   // end of phrase: land on the root
            {
                p = anchor;
                for (int d = 0; d < 12; ++d) { if ((p - d) % 12 == c.root && p - d >= lo) { p -= d; break; } if ((p + d) % 12 == c.root && p + d <= hi) { p += d; break; } }
            }
            while (p > hi) p -= 12;
            while (p < lo) p += 12;
            if (lockToKey) p = snapToScale (p);
            const int len = rh[k].second;
            const int vel = strong ? 104 : (step % 2 == 0 ? 92 : 82);
            addNote (ti, p, bar * 4.0 + step * 0.25, std::max (0.25, len * 0.25 - 0.03), vel);
        }
    }
}

// ---------------------------------------------------------------------------
// Key finding (Krumhansl-Kessler 1982 profiles, correlation over duration-weighted
// pitch classes of every note in the project).
// ---------------------------------------------------------------------------
bool ProjectModel::detectKey()
{
    double pc[12] = {};
    double total = 0.0;
    for (const auto& t : tracks)
        for (const auto& n : t.notes) { pc[n.pitch % 12] += n.lengthBeats; total += n.lengthBeats; }
    if (total <= 0.0) return false;
    static const double maj[12] = { 6.35, 2.23, 3.48, 2.33, 4.38, 4.09, 2.52, 5.19, 2.39, 3.66, 2.29, 2.88 };
    static const double mi[12]  = { 6.33, 2.68, 3.52, 5.38, 2.60, 3.53, 2.54, 4.75, 3.98, 2.69, 3.34, 3.17 };
    auto corr = [&] (const double* prof, int root)
    {
        double mx = 0, my = 0;
        for (int i = 0; i < 12; ++i) { mx += prof[(i - root + 12) % 12]; my += pc[i]; }
        mx /= 12; my /= 12;
        double sxy = 0, sxx = 0, syy = 0;
        for (int i = 0; i < 12; ++i)
        {
            const double a = prof[(i - root + 12) % 12] - mx, b = pc[i] - my;
            sxy += a * b; sxx += a * a; syy += b * b;
        }
        return sxy / std::sqrt (sxx * syy + 1e-12);
    };
    double best = -2; int bestRoot = keyRoot; bool bestMinor = true;
    for (int r = 0; r < 12; ++r)
    {
        const double a = corr (maj, r), b = corr (mi, r) + 0.01;   // tiny tie-break towards minor (club music)
        if (a > best) { best = a; bestRoot = r; bestMinor = false; }
        if (b > best) { best = b; bestRoot = r; bestMinor = true; }
    }
    keyRoot = bestRoot;
    scaleType = bestMinor ? ScaleType::NaturalMinor : ScaleType::Major;
    return true;
}

// ---------------------------------------------------------------------------
// Tension per bar. A light version of the tonal tension profile of
// Navarro-Caceres et al. (Entropy 2020), using their weights: dissonance 0.402,
// hierarchical tension 0.246, tonal distance 0.202, voice leading 0.193.
// ---------------------------------------------------------------------------
std::vector<float> ProjectModel::tensionPerBar() const
{
    std::vector<float> out ((size_t) numBars, -1.0f);
    std::vector<int> prev;
    for (int bar = 0; bar < numBars; ++bar)
    {
        auto slot = chordAtBeat (bar * 4.0 + 0.01);
        if (! slot) { prev.clear(); continue; }
        const auto& c = slot->chord;
        auto iv = chordIntervals (c.quality);

        // dissonance: interval classes present in the chord
        double dis = 0.0; int pairs = 0;
        for (size_t a = 0; a < iv.size(); ++a)
            for (size_t b = a + 1; b < iv.size(); ++b)
            {
                int ic = std::abs (iv[b] - iv[a]) % 12; if (ic > 6) ic = 12 - ic;
                static const double w[7] = { 0.0, 1.0, 0.45, 0.15, 0.1, 0.05, 0.8 };
                dis += w[ic]; ++pairs;
            }
        dis = pairs ? std::min (1.0, dis / pairs * 2.2) : 0.0;

        // hierarchical: harmonic function by scale degree
        int deg = -1;
        auto sc = scaleIntervals (scaleType);
        for (int d = 0; d < (int) sc.size(); ++d) if ((keyRoot + sc[(size_t) d]) % 12 == c.root) deg = d;
        static const double fn[7] = { 0.0, 0.7, 0.3, 0.5, 0.85, 0.3, 0.6 };
        const double hier = deg < 0 ? 1.0 : fn[deg % 7];

        // tonal distance: steps round the circle of fifths from the tonic
        int fifths = ((c.root - keyRoot) * 7 % 12 + 12) % 12; if (fifths > 6) fifths = 12 - fifths;
        const double dist = fifths / 6.0;

        // voice leading: how far the voices travel from the previous chord
        auto v = voiceChord (c, slot->inversion, prev, 57);
        double vl = 0.0;
        if (! prev.empty())
        {
            for (int p : v) { int m = 99; for (int q : prev) m = std::min (m, std::abs (p - q)); vl += m; }
            vl = std::min (1.0, vl / (v.size() * 3.0));
        }
        prev = v;
        out[(size_t) bar] = (float) juce_clamp_double (0.402 * dis + 0.246 * hier + 0.202 * dist + 0.193 * vl, 0.0, 1.0);
    }
    return out;
}

double ProjectModel::swingBeat (double b) const
{
    if (swing <= 0.501) return b;
    const double eighth = std::floor (b / 0.5) * 0.5, p = b - eighth;     // position inside the 8th
    const double split = 0.5 * swing;                                     // where the 2nd 16th now starts
    return eighth + (p < 0.25 ? p / 0.25 * split : split + (p - 0.25) / 0.25 * (0.5 - split));
}

void ProjectModel::applyGroove()
{
    if (swing <= 0.501) return;
    for (auto& t : tracks)
        for (auto& n : t.notes)
        {
            const double s = swingBeat (n.startBeat), e = swingBeat (n.startBeat + n.lengthBeats);
            n.startBeat = s;
            n.lengthBeats = std::max (0.03, e - s);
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
    addTrack ("Chords",   0xff7fd8be, VoicePreset::WarmEPiano,  true);
    addTrack ("Melody",   0xff7fb8e8, VoicePreset::Pluck,       false);
    addTrack ("Bass",     0xffa99bea, VoicePreset::WarmSubBass, false);
    addTrack ("Lead",     0xffe58fa8, VoicePreset::SmoothLead,  false);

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
        const int centre = voicing == Voicing::High ? 66 : (voicing == Voicing::Low ? 50 : 57);
        auto pitches = voiceChord (slot.chord, slot.inversion, prevVoicing, centre);
        auto voiced = pitches;                    // what the next chord leads from
        if (voicing == Voicing::Wide && pitches.size() >= 3)
        {
            std::sort (pitches.begin(), pitches.end());
            pitches[pitches.size() - 2] -= 12;    // drop-2: open, pad-like spread
            std::sort (pitches.begin(), pitches.end());
        }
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
        prevVoicing = voiced;
    }
    if (bassFollow && bassStyle >= 0) generateBass ((BassStyle) bassStyle);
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
