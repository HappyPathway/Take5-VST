#include "NrpnSender.h"

juce::MidiBuffer NrpnSender::encode (int channel,
                                     int paramMSB, int paramLSB,
                                     int value)
{
    // channel is 1-based for JUCE MidiMessage helpers
    const int ch = juce::jlimit (1, 16, channel);

    juce::MidiBuffer buf;
    int ts = 0;
    buf.addEvent (juce::MidiMessage::controllerEvent (ch, 99, paramMSB & 0x7F), ts++); // NRPN MSB
    buf.addEvent (juce::MidiMessage::controllerEvent (ch, 98, paramLSB & 0x7F), ts++); // NRPN LSB
    buf.addEvent (juce::MidiMessage::controllerEvent (ch,  6, (value >> 7) & 0x7F), ts++); // Data MSB
    buf.addEvent (juce::MidiMessage::controllerEvent (ch, 38, value & 0x7F), ts++);         // Data LSB
    return buf;
}

void NrpnSender::send (juce::MidiOutput* midiOutput,
                        int channel,
                        int paramMSB, int paramLSB,
                        int value)
{
    if (midiOutput == nullptr)
        return;

    auto buf = encode (channel, paramMSB, paramLSB, value);
    for (const auto meta : buf)
        midiOutput->sendMessageNow (meta.getMessage());
}
