#include "PluginProcessor.h"
#include "PluginEditor.h"

// ─────────────────────────────────────────────────────────────────────────────
// Construction / destruction
// ─────────────────────────────────────────────────────────────────────────────

Take5Processor::Take5Processor()
    : AudioProcessor (BusesProperties()),   // no audio buses
      apvts (*this, nullptr, "Take5State", createParameterLayout())
{
    // Listen to every parameter so we can forward changes to the hardware
    for (const auto& d : kNrpnTable) {
        if (d.paramId == nullptr) break;
        apvts.addParameterListener (d.paramId, this);
    }
    // Also listen to mod matrix params
    for (int slot = 1; slot <= 16; ++slot) {
        auto s = juce::String (slot);
        apvts.addParameterListener ("mod" + s + "_source", this);
        apvts.addParameterListener ("mod" + s + "_dest",   this);
        apvts.addParameterListener ("mod" + s + "_amount", this);
    }

    usbMidi.onConnectionChanged = [this] (bool connected) {
        if (connected)
            pushAllToHardware();
    };

    usbMidi.onSysExReceived = [this] (const juce::MidiMessage& /*msg*/) {
        // TODO Phase 2: parse incoming SysEx dump to update plugin state
    };

    usbMidi.onNrpnReceived = [this] (int /*channel*/, int pMSB, int pLSB, int value) {
        // Find the parameter in the table and update the APVTS
        for (const auto& d : kNrpnTable) {
            if (d.paramId == nullptr) break;
            if (d.msb == (uint8_t)pMSB && d.lsb == (uint8_t)pLSB) {
                if (auto* param = apvts.getParameter (d.paramId)) {
                    suppressParamEcho = true;
                    param->setValueNotifyingHost (
                        param->convertTo0to1 ((float) value));
                    suppressParamEcho = false;
                }
                break;
            }
        }
    };

    usbMidi.start();
}

Take5Processor::~Take5Processor()
{
    usbMidi.stop();

    for (const auto& d : kNrpnTable) {
        if (d.paramId == nullptr) break;
        apvts.removeParameterListener (d.paramId, this);
    }
    for (int slot = 1; slot <= 16; ++slot) {
        auto s = juce::String (slot);
        apvts.removeParameterListener ("mod" + s + "_source", this);
        apvts.removeParameterListener ("mod" + s + "_dest",   this);
        apvts.removeParameterListener ("mod" + s + "_amount", this);
    }
}

// ─────────────────────────────────────────────────────────────────────────────
// Bus layout — MIDI-only (no audio)
// ─────────────────────────────────────────────────────────────────────────────

bool Take5Processor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    // Refuse any audio channels
    if (layouts.getMainInputChannelSet()  != juce::AudioChannelSet::disabled()
     && layouts.getMainInputChannelSet()  != juce::AudioChannelSet::mono()
     && layouts.getMainInputChannelSet()  != juce::AudioChannelSet::stereo())
        return false;
    if (layouts.getMainOutputChannelSet() != juce::AudioChannelSet::disabled()
     && layouts.getMainOutputChannelSet() != juce::AudioChannelSet::mono()
     && layouts.getMainOutputChannelSet() != juce::AudioChannelSet::stereo())
        return false;
    return true;
}

// ─────────────────────────────────────────────────────────────────────────────
// Audio thread
// ─────────────────────────────────────────────────────────────────────────────

void Take5Processor::prepareToPlay (double /*sampleRate*/, int /*samplesPerBlock*/) {}

void Take5Processor::releaseResources() {}

void Take5Processor::processBlock (juce::AudioBuffer<float>& audio, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;

    // Zero any audio (we are MIDI-only)
    audio.clear();

    // Pass MIDI notes from host through to the Take 5 USB output
    for (const auto meta : midi)
    {
        const auto msg = meta.getMessage();
        if (msg.isNoteOnOrOff() || msg.isPitchWheel() || msg.isAftertouch() || msg.isChannelPressure())
            usbMidi.sendMessage (msg);
    }
}

// ─────────────────────────────────────────────────────────────────────────────
// Parameter changes → NRPN
// ─────────────────────────────────────────────────────────────────────────────

void Take5Processor::parameterChanged (const juce::String& paramId, float newValue)
{
    if (suppressParamEcho)
        return;
    const int rawValue = juce::roundToInt (newValue);
    sendNrpnForParam (paramId, rawValue);
}

void Take5Processor::sendNrpnForParam (const juce::String& paramId, int rawValue)
{
    // Standard NRPN table lookup
    if (const auto* desc = nrpnForParam (paramId.toRawUTF8()))
    {
        auto buf = NrpnSender::encode (kMidiChannel, desc->msb, desc->lsb, rawValue);
        usbMidi.sendBuffer (buf);
        return;
    }

    // Mod matrix slot params: "modN_source", "modN_dest", "modN_amount"
    if (paramId.startsWith ("mod") && paramId.contains ("_"))
    {
        const int slot = paramId.substring (3).getIntValue() - 1; // 0-based
        if (slot < 0 || slot >= 16) return;

        ModSlotNrpn nrpn;
        if      (paramId.endsWith ("_source")) nrpn = modSourceNrpn (slot);
        else if (paramId.endsWith ("_dest"))   nrpn = modDestNrpn   (slot);
        else if (paramId.endsWith ("_amount")) nrpn = modAmountNrpn (slot);
        else return;

        auto buf = NrpnSender::encode (kMidiChannel, nrpn.msb, nrpn.lsb, rawValue);
        usbMidi.sendBuffer (buf);
    }
}

void Take5Processor::pushAllToHardware()
{
    // Walk every NRPN-table parameter and send its current value
    for (const auto& d : kNrpnTable) {
        if (d.paramId == nullptr) break;
        if (auto* param = apvts.getParameter (d.paramId)) {
            const int raw = juce::roundToInt (
                param->convertFrom0to1 (param->getValue()));
            auto buf = NrpnSender::encode (kMidiChannel, d.msb, d.lsb, raw);
            usbMidi.sendBuffer (buf);
        }
    }

    // Mod matrix
    for (int slot = 0; slot < 16; ++slot) {
        auto s = juce::String (slot + 1);
        auto sendSlotParam = [&] (const juce::String& suffix, ModSlotNrpn nrpn) {
            if (auto* param = apvts.getParameter ("mod" + s + suffix)) {
                const int raw = juce::roundToInt (
                    param->convertFrom0to1 (param->getValue()));
                auto buf = NrpnSender::encode (kMidiChannel, nrpn.msb, nrpn.lsb, raw);
                usbMidi.sendBuffer (buf);
            }
        };
        sendSlotParam ("_source", modSourceNrpn (slot));
        sendSlotParam ("_dest",   modDestNrpn   (slot));
        sendSlotParam ("_amount", modAmountNrpn (slot));
    }
}

// ─────────────────────────────────────────────────────────────────────────────
// State persistence
// ─────────────────────────────────────────────────────────────────────────────

void Take5Processor::getStateInformation (juce::MemoryBlock& destData)
{
    auto xml = apvts.copyState().createXml();
    if (xml != nullptr)
        copyXmlToBinary (*xml, destData);
}

void Take5Processor::setStateInformation (const void* data, int sizeInBytes)
{
    auto xml = getXmlFromBinary (data, sizeInBytes);
    if (xml != nullptr && xml->hasTagName (apvts.state.getType()))
        apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

// ─────────────────────────────────────────────────────────────────────────────
// Editor
// ─────────────────────────────────────────────────────────────────────────────

juce::AudioProcessorEditor* Take5Processor::createEditor()
{
    return new Take5Editor (*this);
}

// Required by JUCE plugin client
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new Take5Processor();
}
