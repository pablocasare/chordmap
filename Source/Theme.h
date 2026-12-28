#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include "BinaryData.h"
#include "MusicTheory.h"

namespace twui
{

namespace col
{
    inline const juce::Colour bg          { 0xff141518 };
    inline const juce::Colour bgDeep      { 0xff0e0f11 };
    inline const juce::Colour panel       { 0xff1a1b1f };
    inline const juce::Colour panelAlt    { 0xff1f2125 };
    inline const juce::Colour card        { 0xff222428 };
    inline const juce::Colour cardHover   { 0xff2a2c31 };
    inline const juce::Colour border      { 0xff2e3035 };
    inline const juce::Colour borderHi    { 0xff3c3f45 };

    inline const juce::Colour teal        { 0xff7fd8be };
    inline const juce::Colour tealDeep    { 0xff1d3a32 };
    inline const juce::Colour purple      { 0xffa99bea };
    inline const juce::Colour magenta     { 0xffa99bea };
    inline const juce::Colour purpleDeep  { 0xff27224a };
    inline const juce::Colour amber       { 0xffe0b36a };
    inline const juce::Colour slate       { 0xff8a93a3 };
    inline const juce::Colour sky         { 0xff7fb8e8 };
    inline const juce::Colour pink        { 0xffe58fa8 };

    inline const juce::Colour ink         { 0xffe9e7e2 };
    inline const juce::Colour sub         { 0xff9b9da3 };
    inline const juce::Colour dim         { 0xff686b72 };
    inline const juce::Colour faint       { 0xff353a44 };

    inline const juce::Colour laneScale   { 0xff1c1d21 };
    inline const juce::Colour laneOut     { 0xff151619 };
    inline const juce::Colour gridLine    { 0xff1f2024 };
    inline const juce::Colour gridBeat    { 0xff27292d };
    inline const juce::Colour gridBar     { 0xff393b41 };
    inline const juce::Colour playhead    { 0xffeae6dc };

    inline const juce::Colour ivory       { 0xffeae6dc };   // primary buttons
    inline const juce::Colour onAccent    { 0xff151515 };   // text on the lime accent

    inline juce::Colour forCategory (tw::ChordCategory cat)
    {
        switch (cat)
        {
            case tw::ChordCategory::Major:            return teal;
            case tw::ChordCategory::Minor:            return magenta;
            case tw::ChordCategory::DominantExtended: return amber;
            default:                                  return slate;
        }
    }
} // namespace col

struct Fonts
{
    juce::Typeface::Ptr black, bold, medium, mono;

    Fonts()
    {
        black  = juce::Typeface::createSystemTypefaceFor (BinaryData::InterBlack_otf,     BinaryData::InterBlack_otfSize);
        bold   = juce::Typeface::createSystemTypefaceFor (BinaryData::InterBold_otf,      BinaryData::InterBold_otfSize);
        medium = juce::Typeface::createSystemTypefaceFor (BinaryData::InterMedium_otf,    BinaryData::InterMedium_otfSize);
        mono   = juce::Typeface::createSystemTypefaceFor (BinaryData::SpaceMonoBold_ttf,  BinaryData::SpaceMonoBold_ttfSize);
    }

    juce::Font blk  (float h) const { return juce::Font (juce::FontOptions (black).withHeight (h)); }
    juce::Font bld  (float h) const { return juce::Font (juce::FontOptions (bold).withHeight (h)); }
    juce::Font med  (float h) const { return juce::Font (juce::FontOptions (medium).withHeight (h)); }
    juce::Font mon  (float h) const { return juce::Font (juce::FontOptions (mono).withHeight (h)); }
    juce::Font caps (float h) const
    {
        auto f = bld (h);
        f.setExtraKerningFactor (0.12f);
        return f;
    }
};

class ChordMapLookAndFeel : public juce::LookAndFeel_V4
{
public:
    explicit ChordMapLookAndFeel (const Fonts& f) : fonts (f)
    {
        setColour (juce::PopupMenu::backgroundColourId, col::panel);
        setColour (juce::PopupMenu::textColourId, col::ink);
        setColour (juce::PopupMenu::highlightedBackgroundColourId, col::cardHover);
        setColour (juce::PopupMenu::highlightedTextColourId, col::teal);

        setColour (juce::ComboBox::backgroundColourId, col::card);
        setColour (juce::ComboBox::textColourId, col::ink);
        setColour (juce::ComboBox::outlineColourId, col::border);
        setColour (juce::ComboBox::arrowColourId, col::sub);
    }

    void drawComboBox (juce::Graphics& g, int width, int height, bool /*isButtonDown*/,
                       int /*buttonX*/, int /*buttonY*/, int /*buttonW*/, int /*buttonH*/,
                       juce::ComboBox& box) override
    {
        auto r = juce::Rectangle<float> (0.5f, 0.5f, (float) width - 1.0f, (float) height - 1.0f);
        g.setColour (box.isMouseOver() ? col::cardHover : col::card);
        g.fillRoundedRectangle (r, 6.0f);
        g.setColour (col::border);
        g.drawRoundedRectangle (r, 6.0f, 1.0f);

        juce::Path arrow;
        float ax = (float) width - 14.0f;
        float ay = (float) height * 0.5f - 2.0f;
        arrow.addTriangle (ax, ay, ax + 7.0f, ay, ax + 3.5f, ay + 4.5f);
        g.setColour (col::sub);
        g.fillPath (arrow);
    }

    juce::Font getComboBoxFont (juce::ComboBox&) override { return fonts.med (12.5f); }
    juce::Font getPopupMenuFont() override { return fonts.med (12.5f); }

    void positionComboBoxText (juce::ComboBox& box, juce::Label& label) override
    {
        label.setBounds (8, 1, box.getWidth() - 24, box.getHeight() - 2);
        label.setFont (getComboBoxFont (box));
        label.setColour (juce::Label::textColourId, col::ink);
    }

    void drawLinearSlider (juce::Graphics& g, int x, int y, int width, int height,
                           float sliderPos, float /*minSliderPos*/, float /*maxSliderPos*/,
                           const juce::Slider::SliderStyle style, juce::Slider& slider) override
    {
        if (style == juce::Slider::LinearBar)
        {
            auto r = juce::Rectangle<float> ((float) x + 0.5f, (float) y + 0.5f, (float) width - 1.0f, (float) height - 1.0f);
            juce::ignoreUnused (sliderPos);
            g.setColour (slider.isMouseOverOrDragging() ? col::cardHover : col::card);
            g.fillRoundedRectangle (r, 8.0f);
            g.setColour (col::border);
            g.drawRoundedRectangle (r, 8.0f, 1.0f);
            return;
        }
        float cy = (float) y + (float) height * 0.5f;
        float trackH = 4.0f;
        auto track = juce::Rectangle<float> ((float) x, cy - trackH * 0.5f, (float) width, trackH);
        g.setColour (col::bgDeep);
        g.fillRoundedRectangle (track, 2.0f);

        auto fill = track.withRight (sliderPos);
        g.setColour (slider.isMouseOverOrDragging() ? col::teal : col::teal.withAlpha (0.8f));
        g.fillRoundedRectangle (fill, 2.0f);

        g.setColour (col::ink);
        g.fillEllipse (sliderPos - 5.0f, cy - 5.0f, 10.0f, 10.0f);
    }

    juce::Label* createSliderTextBox (juce::Slider& s) override
    {
        auto* l = LookAndFeel_V4::createSliderTextBox (s);
        l->setFont (fonts.bld (13.0f));
        l->setColour (juce::Label::textColourId, col::ink);
        l->setColour (juce::Label::backgroundColourId, juce::Colours::transparentBlack);
        l->setColour (juce::Label::outlineColourId, juce::Colours::transparentBlack);
        l->setJustificationType (juce::Justification::centred);
        return l;
    }

private:
    const Fonts& fonts;
};

} // namespace twui
