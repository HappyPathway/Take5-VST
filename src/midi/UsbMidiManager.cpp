#include "UsbMidiManager.h"

UsbMidiManager::UsbMidiManager()
{
    inputCallback.owner = this;
}

UsbMidiManager::~UsbMidiManager()
{
    stop();
}

void UsbMidiManager::start()
{
    tryConnect();
    startTimer (kReconnectIntervalMs);
}

void UsbMidiManager::stop()
{
    stopTimer();
    disconnect();
}

void UsbMidiManager::timerCallback()
{
    if (! connected.load())
        tryConnect();
}

void UsbMidiManager::tryConnect()
{
    juce::ScopedLock sl (lock);

    // Search outputs
    juce::String outId, inId;
    DBG ("UsbMidiManager: scanning MIDI outputs...");
    for (const auto& dev : juce::MidiOutput::getAvailableDevices())
    {
        DBG ("  OUT: " << dev.name);
        if (dev.name.containsIgnoreCase (kDeviceNameFragment))
        {
            outId = dev.identifier;
            break;
        }
    }
    DBG ("UsbMidiManager: scanning MIDI inputs...");
    for (const auto& dev : juce::MidiInput::getAvailableDevices())
    {
        DBG ("  IN:  " << dev.name);
        if (dev.name.containsIgnoreCase (kDeviceNameFragment))
        {
            inId = dev.identifier;
            break;
        }
    }
    DBG ("UsbMidiManager: outId=" << outId << " inId=" << inId);

    if (outId.isEmpty())
    {
        DBG ("UsbMidiManager: device not found");
        return; // device not found yet
    }

    // Already connected to the same device?
    if (output != nullptr && connected.load())
        return;

    output = juce::MidiOutput::openDevice (outId);
    DBG ("UsbMidiManager: openDevice(out) -> " << (output != nullptr ? "OK" : "FAILED"));
    if (output == nullptr)
        return;

    if (inId.isNotEmpty())
    {
        input = juce::MidiInput::openDevice (inId, &inputCallback);
        DBG ("UsbMidiManager: openDevice(in)  -> " << (input != nullptr ? "OK" : "FAILED"));
        if (input != nullptr)
            input->start();
    }

    connected.store (true);
    DBG ("UsbMidiManager: connected = true");

    if (onConnectionChanged)
        juce::MessageManager::callAsync ([this] { onConnectionChanged (true); });
}

void UsbMidiManager::disconnect()
{
    juce::ScopedLock sl (lock);
    if (input != nullptr)
    {
        input->stop();
        input.reset();
    }
    output.reset();

    if (connected.exchange (false))
    {
        if (onConnectionChanged)
            juce::MessageManager::callAsync ([this] { onConnectionChanged (false); });
    }
}

void UsbMidiManager::sendMessage (const juce::MidiMessage& msg)
{
    juce::ScopedLock sl (lock);
    if (output != nullptr)
        output->sendMessageNow (msg);
}

void UsbMidiManager::sendBuffer (const juce::MidiBuffer& buf)
{
    juce::ScopedLock sl (lock);
    if (output == nullptr)
        return;
    for (const auto meta : buf)
        output->sendMessageNow (meta.getMessage());
}

void UsbMidiManager::InputCallback::handleIncomingMidiMessage (juce::MidiInput*,
                                                                const juce::MidiMessage& msg)
{
    if (owner == nullptr)
        return;

    // SysEx from Take 5 (Sequential manufacturer ID = 0x01)
    if (msg.isSysEx() && msg.getSysExDataSize() >= 2 && msg.getSysExData()[0] == 0x01)
    {
        if (owner->onSysExReceived)
            juce::MessageManager::callAsync ([cb = owner->onSysExReceived, msg] { cb (msg); });
        return;
    }

    // Decode incoming NRPN (CC99/98/6/38 sequence)
    if (msg.isController())
    {
        const int ch  = msg.getChannel();
        const int cc  = msg.getControllerNumber();
        const int val = msg.getControllerValue();

        if      (cc == 99) { nrpnState.paramMSB = val; nrpnState.paramLSB = -1; }
        else if (cc == 98) { nrpnState.paramLSB = val; }
        else if (cc == 6)  { nrpnState.dataMSB  = val; }
        else if (cc == 38)
        {
            if (nrpnState.paramMSB >= 0 && nrpnState.paramLSB >= 0)
            {
                const int value = (nrpnState.dataMSB << 7) | val;
                const int pMSB  = nrpnState.paramMSB;
                const int pLSB  = nrpnState.paramLSB;
                nrpnState.paramMSB = nrpnState.paramLSB = -1;

                if (owner->onNrpnReceived)
                    juce::MessageManager::callAsync (
                        [cb = owner->onNrpnReceived, ch, pMSB, pLSB, value]
                        { cb (ch, pMSB, pLSB, value); });
            }
        }
    }
}
