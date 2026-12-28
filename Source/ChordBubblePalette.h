#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include "PluginProcessor.h"
#include "Theme.h"
#include <functional>
#include <vector>

class ChordBubblePalette : public juce::Component
{
public:
    ChordBubblePalette (ChordMapProcessor& processor, const twui::Fonts& fonts);

    void refreshMatches (const std::vector<int>& selectedNoteIds = {});
    void paint (juce::Graphics& g) override;
    void resized() override;

    void mouseMove (const juce::MouseEvent& e) override;
    void mouseExit (const juce::MouseEvent& e) override;
    void mouseDown (const juce::MouseEvent& e) override;
    void mouseDrag (const juce::MouseEvent& e) override;
    void mouseDoubleClick (const juce::MouseEvent& e) override;

    std::function<void()> onCloseRequested;
    std::function<void (int barIndex, const tw::ChordSpec&)> onPlaceChordAtBar;

private:
    struct BubbleItem
    {
        tw::ChordMatch match;
        juce::Point<float> center;
        float radius = 26.0f;
    };

    ChordMapProcessor& proc;
    const twui::Fonts& fonts;

    std::vector<tw::ChordMatch> allMatches;
    std::vector<BubbleItem> bubbles;
    bool diatonicOnly = false;
    int hoverIndex = -1;
    int selectedIndex = 0;
    bool dragStarted = false;
    int targetBarIndex = 0;
public:
    void setTargetBar (int bar) { targetBarIndex = juce::jmax (0, bar); repaint(); }
private:

    juce::String sourceLabel { "Ostinato" };
    int cachedKeyRoot = 0;
    tw::ScaleType cachedScale = tw::ScaleType::Lydian;
    int cachedNumBars = 4;

    juce::Rectangle<int> headerRect;
    juce::Rectangle<int> canvasRect;
    juce::Rectangle<int> footerRect;
    juce::Rectangle<int> closeBtnRect;
    juce::Rectangle<int> filterAllRect;
    juce::Rectangle<int> filterDiatonicRect;
    std::vector<juce::Rectangle<int>> barBtnRects;

    void rebuildLayout();
    int bubbleAt (juce::Point<float> pt) const;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ChordBubblePalette)
};
