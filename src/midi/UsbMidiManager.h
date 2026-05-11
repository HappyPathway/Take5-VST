#pragma once

#include <juce_audio_devices/juce_audio_devices.h>
#include <functional>
#include <atomic>

// Manages the USB MIDI connection to the Take 5.
// Polls for the device on a 2-second timer and reconnects automatically.
// All public methods are safe to call from any thread.
class UsbMidiManager : private juce::Timer
{
public:
    // Called on the message thread when the connection state changes.
    std::function<void(bool connected)> onConnectionChanged;

    // Called on the message thread when a SysEx message arrives from the Take 5.
    std::function<void(const juce::MidiMessage&)> onSysExReceived;

    // Called on the message thread when a complete NRPN is received from the Take 5.
    // channel is 1-based; paramMSB/paramLSB identify the parameter; value is 14-bit.
    std::function<void(int channel, int paramMSB, int paramLSB, int value)> onNrpnReceived;

    UsbMidiManager();
    ~UsbMidiManager() override;

    // Start polling / auto-connect.  Call once after construction.
    void start();
    void stop();

    bool isConnected() const noexcept { return connected.load(); }

    // Send a single MidiMessage to the Take 5 (thread-safe).
    void sendMessage (const juce::MidiMessage& msg);

    // Send a MidiBuffer to the Take 5 (thread-safe).
    void sendBuffer (const juce::MidiBuffer& buf);

    // Identifier fragment used to match the Take 5 USB device name.
    static constexpr const char* kDeviceNameFragment = "Take5";

private:
    void timerCallback() override;
    void tryConnect();
    void disconnect();

    std::unique_ptr<juce::MidiOutput> output;
    std::unique_ptr<juce::MidiInput>  input;
    juce::CriticalSection             lock;
    std::atomic<bool>                 connected { false };

    // MIDI input callback shim
    struct InputCallback : public juce::MidiInputCallback {
        UsbMidiManager* owner = nullptr;
        void handleIncomingMidiMessage (juce::MidiInput*, const juce::MidiMessage& msg) override;

        // Stateful NRPN decoder — updated on the MIDI input thread
        struct NrpnState {
            int paramMSB = -1, paramLSB = -1, dataMSB = 0;
        } nrpnState;
    } inputCallback;

    static constexpr int kReconnectIntervalMs = 2000;
};
