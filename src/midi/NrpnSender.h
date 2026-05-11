#pragma once

#include <juce_audio_devices/juce_audio_devices.h>

// Stateless helper — encodes a 14-bit NRPN into 4 MidiMessages.
// NRPN protocol:  CC99 = param MSB,  CC98 = param LSB
//                 CC6  = data MSB,   CC38 = data LSB (7 bits each)
class NrpnSender
{
public:
    // Returns a MidiBuffer with 4 messages ready to send.
    static juce::MidiBuffer encode (int channel,
                                    int paramMSB, int paramLSB,
                                    int value);

    // Convenience: encode + send immediately via midiOutput (may be nullptr → no-op).
    static void send (juce::MidiOutput* midiOutput,
                      int channel,
                      int paramMSB, int paramLSB,
                      int value);
};
