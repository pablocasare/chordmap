#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include "BinaryData.h"
#include "MusicTheory.h"

namespace twui
{

namespace col
{
    inline const juce::Colour bg          { 0xff0b1020 };
    inline const juce::Colour bgDeep      { 0xff080c18 };
    inline const juce::Colour panel       { 0xff11192e };
    inline const juce::Colour panelAlt    { 0xff15203b };
    inline const juce::Colour card        { 0xff1b2645 };
    inline const juce::Colour cardHover   { 0xff233158 };
    inline const juce::Colour border      { 0xff26355c };
    inline const juce::Colour borderHi    { 0xff3b4f82 };

    inline const juce::Colour teal        { 0xff2dd4bf };
    inline const juce::Colour tealDeep    { 0xff134e4a };
    inline const juce::Colour purple      { 0xffa78bfa };
    inline const juce::Colour magenta     { 0xffc084fc };
    inline const juce::Colour purpleDeep  { 0xff3b1d6e };
    inline const juce::Colour amber       { 0xfff59e0b };
    inline const juce::Colour slate       { 0xff94a3b8 };
    inline const juce::Colour sky         { 0xff38bdf8 };
    inline const juce::Colour pink        { 0xfff472b6 };

    inline const juce::Colour ink         { 0xffe2e8f0 };
    inline const juce::Colour sub         { 0xff94a3b8 };
    inline const juce::Colour dim         { 0xff64748b };
    inline const juce::Colour faint       { 0xff334155 };

    inline const juce::Colour laneScale   { 0xff111a33 };
    inline const juce::Colour laneOut     { 0xff090e1c };
    inline const juce::Colour gridLine    { 0xff1a2545 };
    inline const juce::Colour gridBeat    { 0xff233157 };
    inline const juce::Colour gridBar     { 0xff354878 };
    inline const juce::Colour playhead    { 0xff38bdf8 };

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
            g.setColour (slider.isMouseOverOrDragging() ? col::cardHover : col::card);
            g.fillRoundedRectangle (r, 6.0f);
            float fillW = std::clamp (sliderPos - (float) x, 0.0f, r.getWidth());
            g.setColour (col::teal.withAlpha (0.16f));
            g.fillRoundedRectangle (r.getX(), r.getY(), fillW, r.getHeight(), 6.0f);
            g.setColour (col::border);
            g.drawRoundedRectangle (r, 6.0f, 1.0f);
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

private:
    const Fonts& fonts;
};

} // namespace twui
