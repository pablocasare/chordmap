#include "MidiExporter.h"
#include <algorithm>
#include <cmath>
#include <fstream>

namespace tw
{
namespace
{
void appendBE16 (std::vector<uint8_t>& buf, uint16_t v)
{
    buf.push_back ((uint8_t) ((v >> 8) & 0xff));
    buf.push_back ((uint8_t) (v & 0xff));
}

void appendBE32 (std::vector<uint8_t>& buf, uint32_t v)
{
    buf.push_back ((uint8_t) ((v >> 24) & 0xff));
    buf.push_back ((uint8_t) ((v >> 16) & 0xff));
    buf.push_back ((uint8_t) ((v >> 8) & 0xff));
    buf.push_back ((uint8_t) (v & 0xff));
}

void appendVLQ (std::vector<uint8_t>& buf, uint32_t v)
{
    uint8_t tmp[5];
    int n = 0;
    tmp[n++] = (uint8_t) (v & 0x7f);
    while ((v >>= 7) > 0)
        tmp[n++] = (uint8_t) ((v & 0x7f) | 0x80);
    for (int i = n - 1; i >= 0; --i)
        buf.push_back (tmp[i]);
}

struct RawEvent
{
    uint32_t tick = 0;
    int sortOrder = 0; // 0 = meta, 1 = noteOff, 2 = noteOn
    std::vector<uint8_t> data;
};

std::vector<uint8_t> encodeTrackChunk (const std::string& trackName,
                                       double bpm,
                                       bool includeTempo,
                                       int channel,
                                       const std::vector<MidiNote>& notes,
                                       uint16_t tpq)
{
    std::vector<RawEvent> evs;

    if (includeTempo)
    {
        uint32_t usPerBeat = (uint32_t) std::llround (60000000.0 / std::clamp (bpm, 30.0, 300.0));
        evs.push_back ({ 0, 0, { 0xff, 0x51, 0x03,
                                 (uint8_t) ((usPerBeat >> 16) & 0xff),
                                 (uint8_t) ((usPerBeat >> 8) & 0xff),
                                 (uint8_t) (usPerBeat & 0xff) } });
    }

    // Track Name Meta Event (0xFF 0x03)
    {
        std::vector<uint8_t> meta = { 0xff, 0x03 };
        appendVLQ (meta, (uint32_t) trackName.size());
        meta.insert (meta.end(), trackName.begin(), trackName.end());
        evs.push_back ({ 0, 0, std::move (meta) });
    }

    uint8_t ch = (uint8_t) (channel & 0x0f);
    for (const auto& n : notes)
    {
        uint32_t onTick  = (uint32_t) std::llround (std::max (0.0, n.startBeat) * tpq);
        uint32_t offTick = (uint32_t) std::llround (std::max (n.startBeat + 0.02, n.startBeat + n.lengthBeats) * tpq);
        if (offTick <= onTick) offTick = onTick + 10;

        uint8_t pitch = (uint8_t) std::clamp (n.pitch, 0, 127);
        uint8_t vel   = (uint8_t) std::clamp (n.velocity, 1, 127);

        evs.push_back ({ onTick,  2, { (uint8_t) (0x90 | ch), pitch, vel } });
        evs.push_back ({ offTick, 1, { (uint8_t) (0x80 | ch), pitch, 0x00 } });
    }

    std::stable_sort (evs.begin(), evs.end(), [] (const RawEvent& a, const RawEvent& b)
    {
        if (a.tick != b.tick) return a.tick < b.tick;
        return a.sortOrder < b.sortOrder;
    });

    std::vector<uint8_t> body;
    uint32_t lastTick = 0;
    for (const auto& e : evs)
    {
        uint32_t delta = (e.tick >= lastTick) ? (e.tick - lastTick) : 0;
        appendVLQ (body, delta);
        body.insert (body.end(), e.data.begin(), e.data.end());
        lastTick = e.tick;
    }

    // End of Track Meta Event
    appendVLQ (body, 0);
    body.push_back (0xff);
    body.push_back (0x2f);
    body.push_back (0x00);

    std::vector<uint8_t> chunk;
    chunk.insert (chunk.end(), { 'M', 'T', 'r', 'k' });
    appendBE32 (chunk, (uint32_t) body.size());
    chunk.insert (chunk.end(), body.begin(), body.end());
    return chunk;
}
} // namespace

std::vector<uint8_t> buildMidiBytes (const ProjectModel& model, int trackIndex)
{
    constexpr uint16_t tpq = 960;
    std::vector<std::vector<uint8_t>> chunks;

    if (trackIndex >= 0 && trackIndex < (int) model.tracks.size())
    {
        const auto& tr = model.tracks[(size_t) trackIndex];
        chunks.push_back (encodeTrackChunk ("TokenWise " + tr.name, model.bpm, true, 0, tr.notes, tpq));
    }
    else
    {
        bool first = true;
        for (size_t i = 0; i < model.tracks.size(); ++i)
        {
            const auto& tr = model.tracks[i];
            if (tr.notes.empty() && ! first) continue;
            chunks.push_back (encodeTrackChunk ("TokenWise " + tr.name, model.bpm, first, (int) (i % 16), tr.notes, tpq));
            first = false;
        }
        if (chunks.empty())
            chunks.push_back (encodeTrackChunk ("TokenWise ChordMap", model.bpm, true, 0, {}, tpq));
    }

    uint16_t format = (chunks.size() > 1) ? 1 : 0;
    std::vector<uint8_t> out;
    out.insert (out.end(), { 'M', 'T', 'h', 'd' });
    appendBE32 (out, 6);
    appendBE16 (out, format);
    appendBE16 (out, (uint16_t) chunks.size());
    appendBE16 (out, tpq);

    for (const auto& c : chunks)
        out.insert (out.end(), c.begin(), c.end());

    return out;
}

bool writeTrackToMidiFile (const ProjectModel& model, int trackIndex, const std::string& filePath)
{
    auto bytes = buildMidiBytes (model, trackIndex);
    std::ofstream os (filePath, std::ios::binary | std::ios::trunc);
    if (! os) return false;
    os.write (reinterpret_cast<const char*> (bytes.data()), (std::streamsize) bytes.size());
    return os.good();
}

bool writeAllTracksToMidiFile (const ProjectModel& model, const std::string& filePath)
{
    return writeTrackToMidiFile (model, -1, filePath);
}

} // namespace tw
