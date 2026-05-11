#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_graphics/juce_graphics.h>

//==============================================================================
// Draws a knob that matches the Sequential Take 5 hardware knob:
//   - Black outer ring with serrated grip texture
//   - Brushed-aluminium silver face
//   - Bright white indicator line
//   - Optional orange ring variant (Cutoff knob)
//==============================================================================
class Take5LookAndFeel : public juce::LookAndFeel_V4
{
public:
    Take5LookAndFeel()
    {
        // Labels over the dark panel
        setColour (juce::Label::textColourId, juce::Colour (0xffcccccc));
        // Slider text-box
        setColour (juce::Slider::textBoxTextColourId,    juce::Colour (0xffaaaaaa));
        setColour (juce::Slider::textBoxBackgroundColourId, juce::Colour (0x00000000));
        setColour (juce::Slider::textBoxOutlineColourId, juce::Colour (0x00000000));
    }

    // Call this on a slider to make it render with an orange accent ring
    static void markAsCutoff (juce::Slider& s) { s.getProperties().set ("cutoff", true); }

    void drawRotarySlider (juce::Graphics& g,
                           int x, int y, int width, int height,
                           float sliderPosProportional,
                           float rotaryStartAngle,
                           float rotaryEndAngle,
                           juce::Slider& slider) override
    {
        const bool isCutoff = slider.getProperties()["cutoff"];
        const float cx = x + width  * 0.5f;
        const float cy = y + height * 0.5f;
        const float outerR = juce::jmin (width, height) * 0.5f - 1.0f;
        const float gripR  = outerR;
        const float faceR  = outerR * 0.68f;   // silver inner disc
        const float angle  = rotaryStartAngle
                           + sliderPosProportional * (rotaryEndAngle - rotaryStartAngle);

        // ── 1. Black serrated grip ring ──────────────────────────────────
        {
            // Base black ring
            g.setColour (juce::Colour (0xff111111));
            g.fillEllipse (cx - gripR, cy - gripR, gripR * 2.0f, gripR * 2.0f);

            // Subtle dark-grey highlight at top-left (3D sheen)
            juce::ColourGradient gripSheen (
                juce::Colour (0xff303030), cx - gripR * 0.4f, cy - gripR * 0.6f,
                juce::Colour (0xff080808), cx + gripR * 0.3f, cy + gripR * 0.5f,
                true);
            g.setGradientFill (gripSheen);
            g.fillEllipse (cx - gripR, cy - gripR, gripR * 2.0f, gripR * 2.0f);

            // Serration "teeth" — short radial lines at the rim
            g.setColour (juce::Colour (0xff2a2a2a));
            const int numTeeth = 24;
            const float toothInner = gripR * 0.84f;
            const float toothOuter = gripR * 0.99f;
            for (int i = 0; i < numTeeth; ++i)
            {
                const float a = juce::MathConstants<float>::twoPi * i / numTeeth;
                const float cos_a = std::cos (a), sin_a = std::sin (a);
                g.drawLine (cx + cos_a * toothInner, cy + sin_a * toothInner,
                            cx + cos_a * toothOuter, cy + sin_a * toothOuter, 1.2f);
            }
        }

        // ── 2. Accent ring (orange for Cutoff, subtle grey for others) ───
        if (isCutoff)
        {
            g.setColour (juce::Colour (0xffcc5500));
            g.drawEllipse (cx - faceR - 2.5f, cy - faceR - 2.5f,
                           (faceR + 2.5f) * 2.0f, (faceR + 2.5f) * 2.0f, 2.5f);
        }

        // ── 3. Brushed-aluminium face ─────────────────────────────────────
        {
            // Radial gradient: bright centre → mid-grey edge
            juce::ColourGradient face (
                juce::Colour (0xffe8e8e8), cx, cy,
                juce::Colour (0xff888888), cx + faceR, cy + faceR,
                true);
            face.addColour (0.35, juce::Colour (0xffd0d0d0));
            face.addColour (0.70, juce::Colour (0xffaaaaaa));
            g.setGradientFill (face);
            g.fillEllipse (cx - faceR, cy - faceR, faceR * 2.0f, faceR * 2.0f);

            // Brushed-metal concentric highlight lines
            g.setColour (juce::Colour (0x18ffffff));
            const int numRings = 5;
            for (int r = 1; r <= numRings; ++r)
            {
                const float rf = faceR * r / (numRings + 1);
                g.drawEllipse (cx - rf, cy - rf, rf * 2.0f, rf * 2.0f, 0.5f);
            }

            // Subtle top-left specular flash
            juce::ColourGradient specular (
                juce::Colour (0x40ffffff), cx - faceR * 0.3f, cy - faceR * 0.55f,
                juce::Colour (0x00ffffff), cx + faceR * 0.2f, cy + faceR * 0.0f,
                false);
            g.setGradientFill (specular);
            g.fillEllipse (cx - faceR, cy - faceR, faceR * 2.0f, faceR * 2.0f);

            // Face border
            g.setColour (juce::Colour (0xff555555));
            g.drawEllipse (cx - faceR, cy - faceR, faceR * 2.0f, faceR * 2.0f, 0.8f);
        }

        // ── 4. White indicator line ───────────────────────────────────────
        {
            const float lineInner = faceR * 0.18f;
            const float lineOuter = faceR * 0.90f;
            const float cos_a = std::cos (angle);
            const float sin_a = std::sin (angle);

            // Thin shadow under the line
            g.setColour (juce::Colour (0x80000000));
            g.drawLine (cx + cos_a * (lineInner + 0.5f) + 0.6f,
                        cy + sin_a * (lineInner + 0.5f) + 0.6f,
                        cx + cos_a * (lineOuter + 0.5f) + 0.6f,
                        cy + sin_a * (lineOuter + 0.5f) + 0.6f, 1.5f);

            // Bright white line
            g.setColour (juce::Colours::white);
            g.drawLine (cx + cos_a * lineInner, cy + sin_a * lineInner,
                        cx + cos_a * lineOuter, cy + sin_a * lineOuter, 2.2f);
        }
    }

    // No textbox border, minimal height
    juce::Slider::SliderLayout getSliderLayout (juce::Slider& slider) override
    {
        juce::Slider::SliderLayout layout;
        layout.sliderBounds = slider.getLocalBounds();
        layout.textBoxBounds = {};
        return layout;
    }

    juce::Label* createSliderTextBox (juce::Slider&) override
    {
        auto* l = new juce::Label();
        l->setJustificationType (juce::Justification::centred);
        l->setFont (juce::Font (10.0f));
        l->setColour (juce::Label::textColourId, juce::Colour (0xffaaaaaa));
        l->setColour (juce::Label::backgroundColourId, juce::Colour (0x00000000));
        l->setColour (juce::Label::outlineColourId, juce::Colour (0x00000000));
        return l;
    }
};
