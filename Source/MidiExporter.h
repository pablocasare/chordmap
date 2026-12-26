#pragma once
#include "ProjectModel.h"
#include <string>
#include <vector>

namespace tw
{

// Writes a clean Standard MIDI File (SMF Format 0 for single track, Format 1 for all tracks)
// with proper tempo meta event, track name, and exact 960 TPQ note timing.
bool writeTrackToMidiFile (const ProjectModel& model, int trackIndex, const std::string& filePath);
bool writeAllTracksToMidiFile (const ProjectModel& model, const std::string& filePath);

// Builds raw SMF bytes in memory (handy for unit tests and direct file writes).
std::vector<uint8_t> buildMidiBytes (const ProjectModel& model, int trackIndex /* -1 for all tracks */);

} // namespace tw
