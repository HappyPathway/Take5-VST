#include "PluginEditor.h"
#include "PluginProcessor.h"
#include "PluginParameters.h"
#include <BinaryData.h>

//==============================================================================
// Knob layout data: paramId, display label, cx, cy at 0.5x panel scale, diameter
// Coordinates measured from the 2562x730 panel image, halved.
//==============================================================================
namespace {
    struct KnobDef {
        const char* paramId;
        const char* label;
        int cx, cy, diam;
        bool isCutoff;
    };

    // Standard small knob diameter at 0.5x
    constexpr int kSmall  = 34;
    // Large cutoff knob
    constexpr int kLarge  = 48;

    constexpr KnobDef kKnobs[] = {
        // Performance (left strip)
        { "overdrive",      "OVER\nDRIVE",  38,  98, kSmall, false },
        { "glide_rate",     "GLIDE",        101, 129, kSmall, false },
        { "vintage",        "VINTAGE",      136, 129, kSmall, false },

        // LFO 1
        { "lfo1_rate",      "FREQ",         110,  44, kSmall, false },
        { "lfo1_amount",    "AMOUNT",       150,  44, kSmall, false },

        // LFO 2
        { "lfo2_rate",      "FREQ",         211,  44, kSmall, false },
        { "lfo2_amount",    "AMOUNT",       248,  44, kSmall, false },

        // Effects
        { "fx_time",        "TIME",         931,  44, kSmall, false },
        { "fx_mix",         "MIX",          969,  44, kSmall, false },

        // Reverb
        { "reverb_mix",     "MIX",         1044,  74, kSmall, false },
        { "reverb_decay",   "DECAY",       1175,  74, kSmall, false },

        // OSC 1
        { "osc1_octave",    "OCTAVE",       200, 140, kSmall, false },
        { "osc1_pitch",     "FREQ",         235, 140, kSmall, false },
        { "osc1_shape",     "WAVE",         272, 140, kSmall, false },

        // OSC 2
        { "osc2_octave",    "OCTAVE",       200, 179, kSmall, false },
        { "osc2_pitch",     "FREQ",         235, 179, kSmall, false },
        { "osc2_shape",     "WAVE",         272, 179, kSmall, false },

        // Mixer
        { "osc1_level",     "OSC 1",        331, 158, kSmall, false },
        { "osc1_sub_level", "SUB",          368, 158, kSmall, false },
        { "osc2_level",     "OSC 2",        404, 158, kSmall, false },
        { "noise_level",    "NOISE",        472, 158, kSmall, false },

        // Filter
        { "resonance",      "RESONANCE",    541, 155, kSmall, false },
        { "drive",          "DRIVE",        579, 155, kSmall, false },
        { "env1_to_filter", "ENV AMT",      618, 155, kSmall, false },
        { "cutoff",         "CUTOFF",       770, 208, kLarge, true  },

        // ENV 1
        { "env1_attack",    "ATTACK",       876, 142, kSmall, false },
        { "env1_decay",     "DECAY",        912, 142, kSmall, false },
        { "env1_sustain",   "SUSTAIN",      948, 142, kSmall, false },
        { "env1_release",   "RELEASE",      984, 142, kSmall, false },

        // ENV 2
        { "env2_attack",    "ATTACK",       876, 194, kSmall, false },
        { "env2_decay",     "DECAY",        912, 194, kSmall, false },
        { "env2_sustain",   "SUSTAIN",      948, 194, kSmall, false },
        { "env2_release",   "RELEASE",      984, 194, kSmall, false },
        { "env2_amount",    "AMOUNT",      1020, 194, kSmall, false },
    };
} // namespace

//==============================================================================
Take5Editor::Take5Editor (Take5Processor& processor)
    : AudioProcessorEditor (processor), proc (processor)
{
    setLookAndFeel (&laf);

    // Load panel image from embedded binary data
    panelImage = juce::ImageCache::getFromMemory (
        BinaryData::panel_png, BinaryData::panel_pngSize);

    // Status bar
    addAndMakeVisible (statusLabel);
    statusLabel.setJustificationType (juce::Justification::centred);
    statusLabel.setFont (juce::Font (13.0f));

    addAndMakeVisible (pushButton);
    pushButton.setColour (juce::TextButton::buttonColourId,   juce::Colour (0xff2a2a2a));
    pushButton.setColour (juce::TextButton::textColourOffId,  juce::Colour (0xffcccccc));
    pushButton.onClick = [this] { proc.pushAllToHardware(); };

    // Add all knobs
    auto& apvts = proc.getAPVTS();
    for (const auto& def : kKnobs)
    {
        // Skip params that aren't in the APVTS (e.g. if param was omitted)
        if (apvts.getParameter (def.paramId) == nullptr)
            continue;
        addKnob (def.paramId, def.label, def.cx, def.cy, def.diam, def.isCutoff);
    }

    startTimerHz (4);
    timerCallback();

    setSize (kEditorW, kEditorH);
}

Take5Editor::~Take5Editor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

//==============================================================================
PanelKnob& Take5Editor::addKnob (const juce::String& paramId,
                                  const juce::String& labelText,
                                  int cx, int cy, int diam, bool isCutoff)
{
    auto* k = knobs.add (new PanelKnob());

    k->slider.setSliderStyle (juce::Slider::RotaryVerticalDrag);
    k->slider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    if (isCutoff)
        Take5LookAndFeel::markAsCutoff (k->slider);

    k->label.setText (labelText, juce::dontSendNotification);
    k->label.setFont (juce::Font (9.5f));
    k->label.setJustificationType (juce::Justification::centred);
    k->label.setColour (juce::Label::textColourId, juce::Colour (0xffbbbbbb));

    k->attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
        proc.getAPVTS(), paramId, k->slider);

    // Store position in component properties for resized()
    k->slider.getProperties().set ("cx", cx);
    k->slider.getProperties().set ("cy", cy);
    k->slider.getProperties().set ("diam", diam);

    addAndMakeVisible (k->slider);
    addAndMakeVisible (k->label);
    return *k;
}

void Take5Editor::layoutKnob (PanelKnob& k, int cx, int cy, int diam)
{
    // Panel sits below the status bar
    const int panelY = kStatusH;
    k.slider.setBounds (cx - diam / 2, panelY + cy - diam / 2, diam, diam);
    // Label below knob, centred
    const int lblW = diam + 20;
    const int lblH = 14;
    k.label.setBounds (cx - lblW / 2, panelY + cy + diam / 2 + 1, lblW, lblH);
}

//==============================================================================
void Take5Editor::timerCallback()
{
    const bool connected = proc.isHardwareConnected();
    statusLabel.setText (connected ? "\u2022 Take 5 connected" : "\u25cb Take 5 not found",
                         juce::dontSendNotification);
    statusLabel.setColour (juce::Label::textColourId,
                           connected ? juce::Colour (0xff66ee66)
                                     : juce::Colour (0xffee8833));
}

void Take5Editor::paint (juce::Graphics& g)
{
    // Dark background behind status bar
    g.fillAll (juce::Colour (0xff111111));

    // Draw panel image scaled to fill the panel area
    if (panelImage.isValid())
    {
        g.drawImage (panelImage,
                     0, kStatusH, kPanelW, kPanelH,
                     0, 0,
                     panelImage.getWidth(), panelImage.getHeight());
    }
    else
    {
        // Fallback gradient if image failed to load
        juce::ColourGradient bg (
            juce::Colour (0xff1e1e1e), 0.0f, (float) kStatusH,
            juce::Colour (0xff101010), 0.0f, (float) kEditorH,
            false);
        g.setGradientFill (bg);
        g.fillRect (0, kStatusH, kPanelW, kPanelH);
    }
}

void Take5Editor::resized()
{
    // Status bar
    auto statusRow = getLocalBounds().removeFromTop (kStatusH).reduced (2, 2);
    pushButton .setBounds (statusRow.removeFromRight (80));
    statusLabel.setBounds (statusRow);

    // Position every knob using the stored cx/cy/diam properties
    for (auto* k : knobs)
    {
        const int cx   = (int) k->slider.getProperties()["cx"];
        const int cy   = (int) k->slider.getProperties()["cy"];
        const int diam = (int) k->slider.getProperties()["diam"];
        layoutKnob (*k, cx, cy, diam);
    }
}
