#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "Take5LookAndFeel.h"

class Take5Processor;

//==============================================================================
// Each knob on the panel: a rotary slider with a text label below it.
//==============================================================================
struct PanelKnob
{
    juce::Slider slider { juce::Slider::RotaryVerticalDrag,
                          juce::Slider::NoTextBox };
    juce::Label  label;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
};

//==============================================================================
class Take5Editor final : public juce::AudioProcessorEditor,
                           private juce::Timer
{
public:
    explicit Take5Editor (Take5Processor& processor);
    ~Take5Editor() override;

    void paint    (juce::Graphics&) override;
    void resized  ()                override;

private:
    void timerCallback() override;

    // Creates one knob and wires its APVTS attachment.
    // cx/cy are panel-image pixel coords at 0.5x scale.
    // isCutoff = true gives the orange accent ring.
    PanelKnob& addKnob (const juce::String& paramId,
                        const juce::String& labelText,
                        int cx, int cy,
                        int knobDiam,
                        bool isCutoff = false);

    void layoutKnob (PanelKnob& k, int cx, int cy, int diam);

    Take5Processor& proc;

    Take5LookAndFeel laf;

    juce::Image      panelImage;  // loaded from BinaryData

    juce::Label      statusLabel;
    juce::TextButton pushButton { "Push All" };

    juce::OwnedArray<PanelKnob> knobs;

    // Editor size: panel image at 0.5x + status bar
    static constexpr int kStatusH = 26;
    static constexpr int kPanelW  = 1281;   // 2562 / 2
    static constexpr int kPanelH  = 365;    // 730  / 2
    static constexpr int kEditorW = kPanelW;
    static constexpr int kEditorH = kPanelH + kStatusH;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Take5Editor)
};
