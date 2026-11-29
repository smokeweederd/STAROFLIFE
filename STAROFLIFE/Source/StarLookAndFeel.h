#pragma once

#include "StarCommon.h"

/** Общий вид: ручки с цветной дугой, кнопки-«таблетки», поля ввода. */
class StarLookAndFeel : public juce::LookAndFeel_V4
{
public:
    StarLookAndFeel()
    {
        setColour (juce::TextEditor::backgroundColourId,   juce::Colour (0xff0d1330));
        setColour (juce::TextEditor::textColourId,         star::col::text);
        setColour (juce::TextEditor::outlineColourId,      star::col::cyan.withAlpha (0.35f));
        setColour (juce::TextEditor::focusedOutlineColourId, star::col::cyan);
        setColour (juce::TextEditor::highlightColourId,    star::col::cyan.withAlpha (0.35f));
        setColour (juce::CaretComponent::caretColourId,    star::col::cyan);
        setColour (juce::Slider::textBoxTextColourId,      star::col::text);
    }

    //==============================================================================
    /** Маленькая ручка: цвет дуги берётся из rotarySliderFillColourId, число рисуется внутри. */
    void drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height,
                           float sliderPos, float startAngle, float endAngle, juce::Slider& s) override
    {
        const float cx = (float) x + (float) width * 0.5f;
        const float cy = (float) y + (float) height * 0.5f;
        const float radius = juce::jmin (width, height) * 0.5f - 6.0f;
        const float angle = startAngle + sliderPos * (endAngle - startAngle);
        const auto fill = s.findColour (juce::Slider::rotarySliderFillColourId);
        const bool enabled = s.isEnabled();

        // корпус
        {
            juce::ColourGradient body (juce::Colour (0xff1b2556), cx, cy - radius, juce::Colour (0xff0a0f2a), cx, cy + radius, false);
            g.setGradientFill (body);
            g.fillEllipse (cx - radius + 7.0f, cy - radius + 7.0f, (radius - 7.0f) * 2.0f, (radius - 7.0f) * 2.0f);
            g.setColour (juce::Colours::white.withAlpha (0.08f));
            g.drawEllipse (cx - radius + 7.0f, cy - radius + 7.0f, (radius - 7.0f) * 2.0f, (radius - 7.0f) * 2.0f, 1.0f);
        }

        const float arcR = radius - 1.0f;
        juce::Path track;
        track.addCentredArc (cx, cy, arcR, arcR, 0.0f, startAngle, endAngle, true);
        g.setColour (juce::Colours::white.withAlpha (0.10f));
        g.strokePath (track, juce::PathStrokeType (4.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        if (sliderPos > 0.002f)
        {
            juce::Path value;
            value.addCentredArc (cx, cy, arcR, arcR, 0.0f, startAngle, angle, true);
            const float a = enabled ? 1.0f : 0.35f;
            g.setColour (fill.withAlpha (0.22f * a));
            g.strokePath (value, juce::PathStrokeType (9.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            g.setColour (fill.withAlpha (a));
            g.strokePath (value, juce::PathStrokeType (4.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }

        // метка
        {
            const float r1 = radius - 12.0f, r2 = radius - 20.0f;
            juce::Path tick;
            tick.startNewSubPath (cx + r1 * std::sin (angle), cy - r1 * std::cos (angle));
            tick.lineTo (cx + r2 * std::sin (angle), cy - r2 * std::cos (angle));
            g.setColour (juce::Colours::white.withAlpha (enabled ? 0.9f : 0.3f));
            g.strokePath (tick, juce::PathStrokeType (2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }

        // число
        g.setColour (star::col::text.withAlpha (enabled ? 1.0f : 0.5f));
        g.setFont (juce::FontOptions (15.0f, juce::Font::bold));
        g.drawText (juce::String (juce::roundToInt (s.getValue())),
                    juce::Rectangle<float> (cx - 24.0f, cy - 4.0f, 48.0f, 20.0f), juce::Justification::centred);
    }

    //==============================================================================
    void drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour& bg,
                               bool highlighted, bool down) override
    {
        auto r = b.getLocalBounds().toFloat().reduced (1.0f);
        auto c = bg;
        if (highlighted) c = c.brighter (0.15f);
        if (down)        c = c.darker (0.2f);
        if (! b.isEnabled()) c = c.withAlpha (0.4f);

        g.setColour (c);
        g.fillRoundedRectangle (r, r.getHeight() * 0.5f);

        const auto edge = b.findColour (juce::TextButton::textColourOffId);
        g.setColour (edge.withAlpha (highlighted ? 0.9f : 0.55f));
        g.drawRoundedRectangle (r, r.getHeight() * 0.5f, 1.4f);
    }

    juce::Font getTextButtonFont (juce::TextButton&, int buttonHeight) override
    {
        return juce::Font (juce::FontOptions (juce::jmin (15.0f, (float) buttonHeight * 0.5f), juce::Font::bold));
    }
};
