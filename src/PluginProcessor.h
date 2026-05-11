#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "PluginParameters.h"
#include "model/Take5State.h"
#include "midi/UsbMidiManager.h"
#include "midi/NrpnSender.h"

class Take5Processor final : public juce::AudioProcessor,
                              private juce::AudioProcessorValueTreeState::Listener
{
public:
    Take5Processor();
    ~Take5Processor() override;

    // ── AudioProcessor interface ────────────────────────────────────────────
    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Take 5 Controller"; }
    bool  acceptsMidi()  const override { return true; }
    bool  producesMidi() const override { return true; }
    bool  isMidiEffect() const override { return false; }

    double getTailLengthSeconds() const override { return 0.0; }

    int  getNumPrograms()    override { return 1; }
    int  getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;

    // ── Public accessors ────────────────────────────────────────────────────
    juce::AudioProcessorValueTreeState& getAPVTS() { return apvts; }
    bool isHardwareConnected() const { return usbMidi.isConnected(); }

    // Sends all current parameter values as NRPNs to the Take 5.
    void pushAllToHardware();

private:
    void parameterChanged (const juce::String& paramId, float newValue) override;
    void sendNrpnForParam (const juce::String& paramId, int rawValue);
    void sendModSlot (int slot); // 0-based

    juce::AudioProcessorValueTreeState apvts;
    UsbMidiManager                      usbMidi;
    Take5State                          state;

    // Set true while applying a hardware-originated NRPN to APVTS,
    // so parameterChanged() doesn't echo it back to the hardware.
    bool suppressParamEcho { false };

    static constexpr int kMidiChannel = 1; // 1-based

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Take5Processor)
};
