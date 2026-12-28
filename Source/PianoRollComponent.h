#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include "PluginProcessor.h"
#include "Theme.h"
#include <functional>
#include <vector>

class PianoRollComponent : public juce::Component,
                           public juce::DragAndDropTarget
{
public:
    static constexpr int ChordLaneH = 80;   // bar ruler + chord row + tension curve
    static constexpr int KeyColW    = 58;
    static constexpr float RowH     = 20.0f;
    static constexpr int MinMidi    = 24; // C1
    static constexpr int MaxMidi    = 84; // C6

    PianoRollComponent (ChordMapProcessor& processor, const twui::Fonts& fonts);

    void syncFromProcessor();
    void centerOnActiveTrack();
    void setPlayheadBeat (double beat);

    std::vector<int> getSelectedNoteIds() const { return selectedNoteIds; }
    void clearSelection() { selectedNoteIds.clear(); repaint(); }

    void paint (juce::Graphics& g) override;
    void resized() override;

    void mouseMove (const juce::MouseEvent& e) override;
    void mouseDown (const juce::MouseEvent& e) override;
    void mouseDrag (const juce::MouseEvent& e) override;
    void mouseUp (const juce::MouseEvent& e) override;
    void mouseDoubleClick (const juce::MouseEvent& e) override;
    void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel) override;
    bool keyPressed (const juce::KeyPress& key) override;

    // Undo / redo (FL-style: Ctrl/Cmd+Z, Ctrl/Cmd+Shift+Z or Ctrl+Y). Call pushUndo() before any edit.
    void pushUndo();
    void undo();
    void redo();
    void deleteSelected();

    // DragAndDropTarget for ChordBubblePalette -> Chord Progression Lane
    bool isInterestedInDragSource (const SourceDetails& dragSourceDetails) override;
    void itemDragMove (const SourceDetails& dragSourceDetails) override;
    void itemDragExit (const SourceDetails& dragSourceDetails) override;
    void itemDropped (const SourceDetails& dragSourceDetails) override;

    std::function<void (const std::vector<int>& selectedNoteIds)> onFindMatchingChords;
    std::function<void()> onModelEdited;
    std::function<void (int bar)> onEmptyChordSlotClicked;

private:
    enum class DragMode { None, DrawNote, MoveNotes, ResizeNote, Marquee, Erase };

    ChordMapProcessor& proc;
    const twui::Fonts& fonts;

    tw::ProjectModel cachedModel;
    double playheadBeat = 0.0;
    float scrollTopMidi = 79.0f; // Top visible MIDI pitch (defaults around G5 -> C3)
    int dropHighlightBar = -1;
    int hoverNoteId = -1;
    int hoverBar = -1;

    std::vector<int> selectedNoteIds;
    std::vector<tw::ProjectModel> undoStack, redoStack;
    bool eraseDidSomething = false;
    bool dragChanged = false;
    void eraseAt (juce::Point<float> pt);
    void moveSelected (int semitones);
    juce::Rectangle<float> chordRemoveRect (int bar) const;
    juce::Rectangle<float> hintBarBounds() const;

    DragMode dragMode = DragMode::None;
    int dragNoteId = -1;
    double dragStartBeat = 0.0;
    int dragStartPitch = 60;
    double dragOrigNoteStart = 0.0;
    double dragOrigNoteLen = 0.5;
    int dragOrigNotePitch = 60;
    juce::Point<float> marqueeStart, marqueeEnd;

    juce::Rectangle<float> gridBounds() const;
    juce::Rectangle<float> chordLaneBounds() const;
    juce::Rectangle<float> keysBounds() const;

    float beatToX (double beat) const;
    double xToBeat (float x) const;
    float pitchToY (int midiPitch) const;
    int yToPitch (float y) const;
    double snapBeat (double beat) const;
    int barAtX (float x) const;

    juce::Rectangle<float> noteRect (const tw::MidiNote& n) const;
    int hitTestNote (juce::Point<float> pt, bool& isRightEdge) const;
    bool isSelected (int noteId) const;
    void clampScroll();

    void showGridContextMenu (juce::Point<int> screenPos);
    void showChordContextMenu (int barIndex, juce::Point<int> screenPos);

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PianoRollComponent)
};
