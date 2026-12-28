#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "PianoRollComponent.h"
#include "PluginProcessor.h"
#include "Theme.h"
#include <functional>
#include <memory>
#include <vector>

// Small custom-drawn button used across the UI (text, icon, toggle, accent).
class PillButton : public juce::Component
{
public:
    enum class Icon { None, Play, Stop, Undo, Redo, Gear, Close, Left, Right, Spark, Dice };
    PillButton (const twui::Fonts& f, juce::String text = {}, Icon icon = Icon::None) : fonts (f), label (std::move (text)), icon (icon)
    {
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
    }

    void setText (const juce::String& t) { if (t != label) { label = t; repaint(); } }
    void setIcon (Icon i)                { if (i != icon) { icon = i; repaint(); } }
    void setToggled (bool t)             { if (t != toggled) { toggled = t; repaint(); } }
    bool isToggled() const noexcept      { return toggled; }
    void setAccent (bool a)              { accent = a; repaint(); }
    void setDropdown (bool d)            { dropdown = d; repaint(); }
    void setRound (bool r)               { round = r; repaint(); }
    void setTooltipText (const juce::String& t) { tip = t; }

    std::function<void()> onClick;

    void paint (juce::Graphics& g) override;
    void mouseEnter (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override  { repaint(); }
    void mouseDown (const juce::MouseEvent&) override  { down = true; repaint(); }
    void mouseUp (const juce::MouseEvent& e) override
    {
        down = false; repaint();
        if (isEnabled() && getLocalBounds().contains (e.getPosition()) && onClick) onClick();
    }

    static void drawIcon (juce::Graphics& g, Icon icon, juce::Rectangle<float> r, juce::Colour c);

private:
    const twui::Fonts& fonts;
    juce::String label, tip;
    Icon icon = Icon::None;
    bool toggled = false, accent = false, dropdown = false, round = false, down = false;
};

class MidiDragTile : public juce::Component
{
public:
    MidiDragTile (ChordMapProcessor& processor, const twui::Fonts& fonts);
    void setTrack (int trackIdx, const juce::String& title, juce::Colour accent);

    void paint (juce::Graphics& g) override;
    void mouseEnter (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override  { repaint(); }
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

// Track tabs across the top of the piano roll.
class TrackTabs : public juce::Component
{
public:
    TrackTabs (ChordMapProcessor& processor, const twui::Fonts& fonts);

    void syncFromProcessor();
    void paint (juce::Graphics& g) override;
    void mouseDown (const juce::MouseEvent& e) override;
    void mouseMove (const juce::MouseEvent& e) override;
    void mouseExit (const juce::MouseEvent&) override { hover = -2; repaint(); }
    int preferredWidth() const;

    std::function<void()> onTrackSelectionChanged;
    std::function<void()> onTracksChanged;
    std::function<void()> onBeforeEdit;

private:
    ChordMapProcessor& proc;
    const twui::Fonts& fonts;
    tw::ProjectModel snap;
    std::vector<juce::Rectangle<int>> tabRects;
    juce::Rectangle<int> addRect;
    int hover = -2;

    void layoutTabs();
    juce::Rectangle<int> dotRect (int i) const;
    void showTrackMenu (int i, juce::Point<int> screenPos);
    void showAddMenu (juce::Point<int> screenPos);
};

// Side panel: chord suggestions for one bar + starter progressions.
class SuggestPanel : public juce::Component
{
public:
    SuggestPanel (ChordMapProcessor& processor, const twui::Fonts& fonts);

    void setBar (int bar);
    int getBar() const noexcept { return bar; }
    void refresh();

    void paint (juce::Graphics& g) override;
    void resized() override;
    void mouseMove (const juce::MouseEvent& e) override;
    void mouseExit (const juce::MouseEvent&) override { hoverRow = -1; hoverIdea = -1; repaint(); }
    void mouseDown (const juce::MouseEvent& e) override;
    void mouseDrag (const juce::MouseEvent& e) override;

    std::function<void (int bar, const tw::ChordSpec&)> onUseChord;
    std::function<void (int idea)> onUseIdea;
    std::function<void()> onSurprise;
    std::function<void()> onClose;

private:
    struct Row { tw::ChordSpec chord; float fit = 0.0f; bool inKey = true; };

    ChordMapProcessor& proc;
    const twui::Fonts& fonts;
    PillButton prevBtn, nextBtn, closeBtn, inKeyBtn;
    std::vector<Row> rows;
    bool basedOnNotes = false;
    bool inKeyOnly = true;
    int bar = 0, numBars = 4;
    int hoverRow = -1, hoverIdea = -1, pressedRow = -1;
    bool dragStarted = false;

    juce::Rectangle<int> rowRect (int i) const;
    juce::Rectangle<int> useRect (int i) const;
    juce::Rectangle<int> ideaRect (int i) const;
    juce::Rectangle<int> surpriseRect() const;
    bool hoverSurprise = false;
    int ideasTop() const;
    int visibleRows() const;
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

    // Helpers for offline QA screenshot rendering
    void setBubblePaletteVisible (bool show, const std::vector<int>& selectedNoteIds = {});
    void setSuggestVisible (bool show, int bar = -1);
    void selectTrackForQA (int trackIndex);
    void addEmptyTrackForQA();
    void loadDemoForQA();
    void forceRefreshUI();

private:
    void timerCallback() override;
    void syncControls();
    void refreshAll();
    void showKeyMenu();
    void showSettingsMenu();
    void layoutTools();

    ChordMapProcessor& proc;
    twui::Fonts fonts;
    twui::ChordMapLookAndFeel lnf { fonts };

    // header
    PillButton playBtn, keyBtn, bars4Btn, bars8Btn, suggestBtn, undoBtn, redoBtn, gearBtn;
    juce::Slider bpmSlider;

    // tool row (changes with the active track)
    juce::OwnedArray<PillButton> styleBtns;   // chord rhythms
    juce::OwnedArray<PillButton> bassBtns;    // bass generators
    PillButton lockBtn, swingBtn, voicingBtn, colorBtn, hookBtn, newTakeBtn, followBtn;
    int hookStyle = 0;
    uint32_t hookSeed = 1;
    void showSwingMenu();
    void showVoicingMenu();
    void showColorMenu();
    void showHookMenu();
    void writeHook (int style, bool newSeed);

    TrackTabs tabs;
    PianoRollComponent pianoRoll;
    SuggestPanel suggest;
    MidiDragTile trackTile, allTile;
    juce::Slider trackVol;

    uint32_t lastModelVersion = 0;
    bool suggestOpen = false;

    static constexpr int HeaderH  = 60;
    static constexpr int TabsH    = 46;
    static constexpr int FooterH  = 62;
    static constexpr int SuggestW = 300;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ChordMapEditor)
};
