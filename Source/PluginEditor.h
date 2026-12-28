#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "ChordBubblePalette.h"
#include "PianoRollComponent.h"
#include "PluginProcessor.h"
#include "Theme.h"
#include <memory>
#include <vector>

class MidiDragTile : public juce::Component
{
public:
    MidiDragTile (ChordMapProcessor& processor, const twui::Fonts& fonts, int trackIdx,
                  const juce::String& title, juce::Colour accent);

    void paint (juce::Graphics& g) override;
    void mouseDrag (const juce::MouseEvent& e) override;
    void mouseUp (const juce::MouseEvent&) override { dragging = false; }

private:
    ChordMapProcessor& proc;
    const twui::Fonts& fonts;
    int trackIndex = -1;
    juce::String label;
    juce::Colour accentCol;
    bool dragging = false;
};

class TrackSidebar : public juce::Component
{
public:
    TrackSidebar (ChordMapProcessor& processor, const twui::Fonts& fonts);

    void syncFromProcessor();
    void paint (juce::Graphics& g) override;
    void mouseDown (const juce::MouseEvent& e) override;
    void mouseDrag (const juce::MouseEvent& e) override;
    void mouseUp (const juce::MouseEvent&) override { draggingVolTrack = -1; }

    std::function<void()> onTrackSelectionChanged;
    std::function<void()> onTracksChanged;
    std::function<void()> onBeforeEdit;   // lets the editor save an undo step

private:
    ChordMapProcessor& proc;
    const twui::Fonts& fonts;
    tw::ProjectModel snap;
    int draggingVolTrack = -1;

    juce::Rectangle<int> cardRect (int index) const;
    juce::Rectangle<int> soloRect (int index) const;
    juce::Rectangle<int> muteRect (int index) const;
    juce::Rectangle<int> volRect (int index) const;
    juce::Rectangle<int> addBtnRect() const;
    juce::Rectangle<int> clearBtnRect() const;
    juce::Rectangle<int> demoBtnRect() const;

    void updateTrackVolumeFromX (int trackIdx, int mouseX);
};

class ChordMapEditor : public juce::AudioProcessorEditor,
                       public juce::DragAndDropContainer,
                       private juce::Timer
{
public:
    explicit ChordMapEditor (ChordMapProcessor& processor);
    ~ChordMapEditor() override;

    void paint (juce::Graphics& g) override;
    void resized() override;
    bool keyPressed (const juce::KeyPress& key) override;

    // Helpers for UI controls & offline QA screenshot rendering
    void setBubblePaletteVisible (bool show, const std::vector<int>& selectedNoteIds = {});
    void selectTrackForQA (int trackIndex);
    void addEmptyTrackForQA();
    void forceRefreshUI();

private:
    void timerCallback() override;
    void rebuildDragTiles();
    void syncTopControls();

    ChordMapProcessor& proc;
    twui::Fonts fonts;
    twui::ChordMapLookAndFeel lnf { fonts };

    // Top bar controls
    juce::TextButton rewindBtn { "|<" };
    juce::TextButton playBtn   { "Play" };
    juce::TextButton loopBtn   { "Loop" };
    juce::TextButton syncBtn   { "Host Sync" };
    juce::Slider     bpmSlider;
    juce::ComboBox   keyBox;
    juce::ComboBox   scaleBox;
    juce::ComboBox   barsBox;
    juce::ComboBox   quantBox;
    juce::TextButton matchBtn  { "Find Matching Chords" };
    juce::TextButton soundBtn  { "Sound On" };
    juce::Slider     masterVolSlider;

    TrackSidebar       sidebar;
    PianoRollComponent pianoRoll;
    ChordBubblePalette bubblePalette;

    std::vector<std::unique_ptr<MidiDragTile>> dragTiles;
    uint32_t lastModelVersion = 0;

    static constexpr int TopBarH    = 58;
    static constexpr int SidebarW   = 216;
    static constexpr int BottomBarH = 62;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ChordMapEditor)
};
