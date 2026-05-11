# Take 5 VST3 Controller Plugin — Implementation Plan

## Overview

A VST3 instrument plugin that provides full software control of the Sequential Take 5
over USB MIDI. The plugin acts as the authoritative state manager for the synth —
no direct interaction with the hardware panel is assumed once the plugin is active.

Focus areas: **modulation matrix** (16 slots × 19 sources × 54 destinations) and
the **step sequencer** (64 steps, 5-note polyphony per step, velocity).

---

## Technology Stack

| Layer | Choice | Reason |
|---|---|---|
| Plugin framework | **JUCE 7** | Best VST3/AU/AAX support, built-in USB MIDI device enumeration, MidiOutput class |
| Language | **C++17** | Required by JUCE and VST3 SDK |
| GUI toolkit | **JUCE** (custom LookAndFeel) | Avoids extra dependencies; pixel-accurate custom controls |
| Build | **CMake + JUCE CMake API** | Modern, CI-friendly |
| MIDI transport | **USB only** (`juce::MidiOutput::openDevice`) | Per spec: no DIN MIDI |
| Parameter encoding | **NRPNs** (preferred by Take 5 manual) | Full range; CCs are limited to 128 values |
| Preset I/O | **SysEx dump/load** | Full patch bidirectional transfer |

---

## VST3 Plugin Architecture

```
┌──────────────────────────────────────────────────────────────┐
│                     DAW / Host                               │
│                                                              │
│   MIDI In ──► [Take5ControllerPlugin] ──► MIDI Out ──►      │
│                        │                  (USB device)       │
│                        │                     │               │
│                   [Editor GUI]           Take 5 Synth        │
│                        │                     │               │
│                        └──── SysEx ◄────────┘               │
└──────────────────────────────────────────────────────────────┘
```

### Component Split

```
Take5Processor    (IComponent + IAudioProcessor)
  - No audio processing (zero-latency MIDI pass-through)
  - Owns the USB MidiOutput handle
  - Sends NRPNs when parameters change via processBlock()
  - Sends SysEx for preset recall/store
  - Receives incoming SysEx from Take 5 to update controller state
  - Persists full synth state in getState()/setState()

Take5Controller   (IEditController)
  - Owns all ~250 VST3 parameters (normalized 0.0–1.0)
  - Drives the custom JUCE editor
  - Implements IMidiMapping for DAW automation lane labeling
  - Bidirectional sync with processor via IConnectionPoint messages
```

### Plugin Category

```
kInstrument | kSynth   (receives notes from host, outputs MIDI to hardware)
```

The plugin exposes **no audio outputs** — it is a MIDI-only instrument. This is a
valid VST3 topology (zero audio buses). The host's MIDI track drives note-on/off
to the Take 5; all parameter control goes through the plugin's GUI/automation.

---

## USB MIDI Connection

```cpp
// On plugin initialization:
auto devices = juce::MidiOutput::getAvailableDevices();
// Filter for device name containing "Take 5"
// Store juce::MidiOutput::Ptr

// NRPN send helper:
void sendNRPN(int paramMSB, int paramLSB, int value, int channel = 1) {
    // CC 99 = NRPN MSB, CC 98 = NRPN LSB
    // CC 6  = Data Entry MSB, CC 38 = Data Entry LSB
    MidiBuffer buf;
    buf.addEvent(MidiMessage::controllerEvent(channel, 99, paramMSB), 0);
    buf.addEvent(MidiMessage::controllerEvent(channel, 98, paramLSB), 1);
    buf.addEvent(MidiMessage::controllerEvent(channel, 6,  value >> 7), 2);
    buf.addEvent(MidiMessage::controllerEvent(channel, 38, value & 0x7F), 3);
    midiOutput->sendBlockOfMessages(buf, Time::getMillisecondCounterHiRes(), sampleRate);
}
```

Device reconnection must be handled gracefully — the Take 5 USB is class-compliant
but will disappear/reappear if power-cycled.

---

## Parameter Map

The Take 5 manual specifies NRPNs as the preferred transmission format. Exact
NRPN numbers must be confirmed against Sequential's full MIDI implementation
document (request from support@sequential.com or SysEx inquiry). The table below
uses logical grouping until confirmed numbers are sourced.

### Oscillators

| Parameter | Range | Notes |
|---|---|---|
| OSC 1 Octave | -2 to +2 | 5 positions |
| OSC 1 Pitch | -7st to +7st | Fine tune, detented at 0 |
| OSC 1 Shape | 0–254 | Continuous: sine→saw→pulse |
| OSC 2 Octave | -2 to +2 | |
| OSC 2 Pitch | -7st to +7st | |
| OSC 2 Shape | 0–254 | |
| Sync 2→1 | Off/On | |
| OSC 1 Key Follow | Off/On | Program menu |
| OSC 2 Key Follow | Off/On | Program menu |
| OSC 1 Glide Amount | 0–127 | Program menu |
| OSC 2 Glide Amount | 0–127 | Program menu |
| OSC 1 Fine Freq | -7st to +7st | Program menu |
| OSC 2 Fine Freq | -7st to +7st | Program menu |

### Mixer

| Parameter | Range | Notes |
|---|---|---|
| OSC 1 Level | 0–127 | |
| OSC 1 Sub Level | 0–127 | |
| OSC 2 Level | 0–127 | |
| FM 2→1 | Off/On | OSC2 FM into OSC1 |
| Noise Level | -127 to +127 | Negative = pink, positive = white |

### Filter

| Parameter | Range | Notes |
|---|---|---|
| Cutoff | 0–1024 | Large range, NRPN 14-bit |
| Resonance | 0–254 | |
| Drive | 0–127 | |
| Key→LPF Freq | 0–127 | Program menu |

### Envelopes (ENV 1 and ENV 2, identical controls)

| Parameter | Range | Notes |
|---|---|---|
| ENV x Attack | 0–127 | |
| ENV x Decay | 0–127 | |
| ENV x Sustain | 0–127 | |
| ENV x Release | 0–127 | |
| ENV x Amount | -127 to +127 | Bipolar |
| ENV x Velocity | Off/On | |
| ENV x Delay | 0–127 | Program menu |
| ENV Routing | 5 states | Filter/Aux × Filter+Amp/Amp/Filter+Gate |

### LFOs (LFO 1 Global and LFO 2 Per-Voice)

| Parameter | Range | Notes |
|---|---|---|
| LFO x Frequency | 0–254 | .022Hz – 500Hz |
| LFO x Amount | 0–127 | |
| LFO x Shape | 5 shapes | Triangle/Saw/RevSaw/Square/S&H |
| LFO x Clock Sync | Off/On | |
| LFO x Destination | 0–53 | Index into destination table |
| LFO x Reset | Off/On | Program menu |

### Effects

| Parameter | Range | Notes |
|---|---|---|
| Effect 1 On | Off/On | |
| Effect 1 Type | 0–10 | 11 effect types |
| Effect 1 Time | 0–127 | |
| Effect 1 Depth/Mix | 0–127 | |
| Effect 1 FBack/Misc | 0–127 | |
| Effect 1 CLK Sync | Off/On | |
| Reverb On | Off/On | |
| Reverb Mix | 0–127 | |
| Reverb Damping | 0–127 | |
| Reverb PreDelay | 0–127 | |
| Reverb Decay | 0–127 | |
| Reverb Tone | 0–127 | |

### Performance

| Parameter | Range | Notes |
|---|---|---|
| Master Volume | 0–127 | Not programmable (global) |
| Overdrive | 0–127 | |
| Vintage | 0–127 | |
| Glide Rate | 0–127 | |
| Glide On | Off/On | |
| Glide Mode | 4 modes | FixedRate/FixedRateA/FixedTime/FixedTimeA |
| Unison Voices | 1–5 | |
| Unison Detune | 0–7 | Program menu |
| Unison Key Mode | Low/High/Last | Program menu |
| Unison Env Retrig | Off/On | Program menu |
| Pitch Bend Up | 0–12 semitones | Program menu |
| Pitch Bend Down | 0–24 semitones | Program menu |
| Program Volume | 0–127 | Program menu |

### Clock / Arpeggiator

| Parameter | Range | Notes |
|---|---|---|
| BPM | 30–250 | |
| Clock Divide | 8 values | 1/2, 1/4, 1/8, 1/8T, 1/16, 1/16T, 1/32, 1/64 |
| ARP On | Off/On | |
| ARP Mode | 5 modes | Up/Down/Up+Down/Random/Assign |
| ARP Octave | 1–3 | |
| ARP Repeat | 0–3 | |
| ARP Relatch | Off/On | Program menu |
| ARP Beat Sync | Off/Quantize | Global |

---

## Modulation Matrix

This is the most complex UI surface. The Take 5 has **16 mod slots**, each with:
- Source (19 options)
- Amount (-127 to +127, bipolar)
- Destination (54 options)

### Sources (19 total)

```
0  = No Source
1  = Osc 2
2  = Noise
3  = LFO 1
4  = LFO 2
5  = Env 1
6  = Env 2
7  = Voice Spread
8  = Pitch Bend
9  = Mod Wheel
10 = Pressure (Aftertouch)
11 = Breath (CC2)
12 = Foot Pedal (CC4)
13 = Expression Pedal (CC11)
14 = Velocity
15 = Note Number
16 = Filter Out
17 = Random
18 = DC
19 = Audio Out
```

### Destinations (54 total)

```
0  = No Dest
1  = Osc 1 Octave         28 = LFO 1 Freq
2  = Osc 2 Octave         29 = LFO 2 Freq
3  = Osc 1 Fine Freq      30 = LFO All Freq
4  = Osc 2 Fine Freq      31 = LFO 1 Amt
5  = Osc All Fine Freq    32 = LFO 2 Amt
6  = Osc 1 Shape          33 = LFO All Amt
7  = Osc 2 Shape          34 = Env 1 Amt
8  = Osc All Shape        35 = Env 2 Amt
9  = Osc 1 Level          36 = Env 1 Attack
10 = Osc 2 Level          37 = Env 2 Attack
11 = Osc FM Level         38 = Env 1 Decay
12 = Sub Level            39 = Env 2 Decay
13 = Noise                40 = Env 1 Release
14 = Drive                41 = Env 2 Release
15 = Cutoff               42 = Mod 1 Amount
16 = Resonance            43 = Mod 2 Amount
17 = Overdrive            44 = Mod 3 Amount
18 = Panning              45 = Mod 4 Amount
19 = FX Mix               46 = Mod 5 Amount
20 = FX Time              47 = Mod 6 Amount
21 = FX Misc              48 = Mod 7 Amount
22 = Reverb Mix           49 = Mod 8 Amount
23 = Reverb Size          50 = Mod 9 Amount
24 = Reverb PreDelay      51 = Mod 10 Amount
25 = Reverb Decay         52 = Mod 11 Amount
26 = Reverb Tone          53 = Mod 12 Amount
27 = (unused slot)        54 = Mod 13–16 Amount
```

### Mod Matrix Internal State

```cpp
struct ModSlot {
    uint8_t source;       // 0–19
    int8_t  amount;       // -127 to +127
    uint8_t destination;  // 0–53
};

ModSlot modMatrix[16];
```

Each slot maps to **three NRPN writes** when any of its values changes.

### Mod Matrix VST3 Parameters

With 16 slots × 3 fields = **48 VST3 parameters** for the mod matrix alone.

```
ParamID base: 0x3000
  slot 0 source:      0x3000
  slot 0 amount:      0x3001
  slot 0 destination: 0x3002
  slot 1 source:      0x3003
  ... etc
```

### GUI Design: Mod Matrix

The matrix panel should be displayed as a **16-row table**:

```
┌───────┬──────────────────┬───────────────┬──────────────────────┐
│ Slot  │ Source           │ Amount        │ Destination          │
├───────┼──────────────────┼───────────────┼──────────────────────┤
│  1    │ [Mod Wheel  ▼]   │ [━━━●━━━ 45]  │ [LFO 1 Amt     ▼]   │
│  2    │ [Pressure   ▼]   │ [━━━━●━━ 60]  │ [Cutoff        ▼]   │
│  3    │ [No Source  ▼]   │ [●━━━━━━━  0]  │ [No Dest       ▼]   │
│ ...   │                  │               │                      │
└───────┴──────────────────┴───────────────┴──────────────────────┘
```

- Source/Destination: `ComboBox` with named options
- Amount: custom bipolar slider (center-zeroed, -127..+127)
- Color-code active slots (amount ≠ 0) vs. empty slots

---

## Step Sequencer

The step sequencer is the other primary focus area.

### Take 5 Sequencer Capabilities
- Up to **64 steps**
- Up to **5 notes** per step (chord)
- Records **note + velocity** per step
- Supports **ties** (extend note across steps via WRITE button)
- Supports **rests** (press PROGRAM SETTINGS during recording)
- Playback speed via BPM control
- Transpose during playback (hold RECORD + play key)
- Saved **with the program** (patch)

### Internal Sequencer State Model

```cpp
struct SeqNote {
    uint8_t midiNote;   // 0–127, 0xFF = rest/empty
    uint8_t velocity;   // 0–127
    bool    isTie;      // extends previous step
};

struct SeqStep {
    SeqNote notes[5];   // up to 5-note chord
    uint8_t noteCount;  // 0 = rest
    bool    isRest;
};

struct SequencerState {
    SeqStep steps[64];
    uint8_t stepCount;   // 1–64 (active steps)
    uint8_t currentStep; // during playback
    bool    isPlaying;
    bool    isRecording;
};
```

### Sequencer → Take 5 Communication

The sequencer state is **not individually addressable via NRPNs** — it is embedded
in the patch SysEx. The workflow is:

1. GUI edits sequencer state locally in plugin memory
2. On user commit (or auto-sync), serialize to a modified SysEx patch dump
3. Send SysEx to Take 5 (MIDI Sysex must be On in Global settings)
4. Take 5 loads the patch including the new sequence

For **real-time playback control** (play/stop/record), simulate button presses via
NRPN or CC if Sequential exposes them; otherwise the user triggers from hardware.

### Sequencer GUI Design

```
┌─────────────────────────────────────────────────────────────────────────────┐
│  ● PLAY  ⏺ RECORD   Steps: [32▼]   BPM: [120]   CLK DIV: [1/16▼]          │
├───┬──────────────────────────────────────────────────────────────────────────┤
│   │ 1    2    3    4    5    6    7    8    9   10   11   12   13   14   15  16│
│C4 │ ●    ●    ─    ●    ●    ─    ●    ─    ●    ●    ─    ●    ─    ─    ●   ─│
│A3 │ ●    ─    ─    ●    ─    ─    ─    ─    ●    ─    ─    ●    ─    ─    ─   ─│
│E3 │ ─    ─    ─    ─    ●    ─    ─    ─    ─    ─    ─    ─    ─    ─    ─   ─│
│   │[vel][vel][ R ][vel][vel][ R ][vel][ R ][vel][vel][ R ][vel][ T ][ T ][vel][R]│
└───┴──────────────────────────────────────────────────────────────────────────┘
```

- Grid: rows = note pitch, columns = steps 1–64 (scrollable)
- Click to toggle note on/off
- Drag vertically on a filled cell to set velocity
- Right-click for rest / tie options
- Chord input: multiple rows active in same column
- Color legend: green = note, gray = rest, blue = tie, velocity intensity = brightness

---

## SysEx Implementation

The Take 5 uses SysEx for complete patch transfer. Format is Sequential-standard:

```
F0 01 [device_id] [command] [data...] F7
```

Sequential manufacturer ID = `0x01`. Device ID for Take 5 = TBD (confirm via
manual supplement or by sending a SysEx identity request `F0 7E 7F 06 01 F7`
and reading the response).

### Commands Needed

| Direction | Command | Purpose |
|---|---|---|
| Host → Take 5 | Dump Preset | Load specific program |
| Take 5 → Host | Dump Preset | Read current program |
| Host → Take 5 | Dump Bank | Load full bank |
| Take 5 → Host | Dump Bank | Backup full bank |

### Plugin State Persistence

`getState()` / `setState()` serialize:

```cpp
struct PluginState {
    // All NRPN-addressable parameters (~250 values)
    uint8_t  oscParams[13];
    uint8_t  mixerParams[5];
    uint16_t filterCutoff;       // 0–1024, 14-bit
    uint8_t  filterParams[2];
    uint8_t  env1Params[7];
    uint8_t  env2Params[7];
    uint8_t  lfo1Params[5];
    uint8_t  lfo2Params[5];
    ModSlot  modMatrix[16];
    uint8_t  arpParams[5];
    uint8_t  effectParams[6];
    uint8_t  reverbParams[5];
    uint8_t  perfParams[8];
    // Sequencer
    SequencerState sequencer;
    // Meta
    char     programName[16];
    uint8_t  bankNumber;
    uint8_t  programNumber;
};
```

---

## Project Directory Structure

```
take5/
├── CMakeLists.txt
├── PLAN.md
├── manual.pdf
├── panel.png
├── src/
│   ├── PluginProcessor.h / .cpp      # Take5Processor (IComponent + IAudioProcessor)
│   ├── PluginEditor.h / .cpp         # Main JUCE editor window
│   ├── PluginParameters.h            # All ParamID constants + NRPN numbers
│   ├── midi/
│   │   ├── UsbMidiManager.h / .cpp   # Device discovery, reconnection, send queue
│   │   ├── NrpnSender.h / .cpp       # NRPN encoding + send
│   │   └── SysExManager.h / .cpp     # SysEx encode/decode, patch transfer
│   ├── model/
│   │   ├── Take5State.h              # Full synth state struct
│   │   ├── ModMatrix.h / .cpp        # 16-slot matrix model
│   │   └── Sequencer.h / .cpp        # 64-step sequencer model
│   └── ui/
│       ├── MainPanel.h / .cpp        # Top-level panel layout
│       ├── OscillatorSection.h / .cpp
│       ├── FilterSection.h / .cpp
│       ├── EnvelopeSection.h / .cpp
│       ├── LfoSection.h / .cpp
│       ├── ModMatrixPanel.h / .cpp   # 16-row mod matrix table
│       ├── SequencerPanel.h / .cpp   # Step grid UI
│       ├── ArpPanel.h / .cpp
│       ├── EffectSection.h / .cpp
│       └── ProgramBrowser.h / .cpp  # Bank/program selector + SysEx library
├── resources/
│   ├── panel.png                     # Reference only
│   └── fonts/
└── tests/
    ├── NrpnTests.cpp
    ├── ModMatrixTests.cpp
    └── SequencerTests.cpp
```

---

## Implementation Phases

### Phase 1 — Foundation (USB MIDI + Basic Parameters)
1. JUCE project skeleton with VST3 target
2. `UsbMidiManager`: enumerate USB devices, detect "Take 5", auto-reconnect
3. `NrpnSender`: encode + send NRPN packets
4. Register ~50 core parameters (oscillators, filter, basic envelope)
5. Minimal UI: knobs bound to parameters that fire NRPNs on change
6. `getState()` / `setState()` roundtrip test

### Phase 2 — Full Parameter Coverage
1. All LFO, envelope, arp, effect, reverb parameters
2. Program browser: select bank/program via NRPN + display name from SysEx
3. SysEx receive parsing to initialize plugin state from hardware on connect
4. Compare / Write buttons (trigger SysEx dump)

### Phase 3 — Modulation Matrix
1. `ModMatrix` model class with change notifications
2. `ModMatrixPanel` 16-row table UI with combo boxes and bipolar sliders
3. NRPN writes on any slot change
4. Slot highlight when amount > 0 and source/dest are non-zero
5. Preset mod routing templates (e.g. "Mod Wheel → Vibrato")

### Phase 4 — Step Sequencer
1. `Sequencer` model with step/note/velocity/tie/rest data
2. `SequencerPanel` grid UI (note-grid view, click-to-enter)
3. Velocity editing per note (drag or double-click)
4. SysEx-based sync: serialize sequencer state into patch dump, send to Take 5
5. Import/export sequencer patterns as JSON for external archiving
6. Playback visualization: highlight current step during Take 5 playback
   (requires clock sync from MIDI in)

### Phase 5 — Polish
1. Dark skin matching hardware aesthetic (black panel, orange accents, red LEDs)
2. MIDI learn on any parameter
3. Undo/redo (JUCE UndoManager on parameter changes)
4. Preset library browser with local storage
5. Plugin → DAW automation: all parameters automatable
6. macOS/Windows builds, notarization

---

## Key Technical Risks

| Risk | Mitigation |
|---|---|
| NRPN numbers not publicly documented | Request from Sequential support; use SysEx identity + parameter dump to reverse-engineer |
| Sequencer state only transferable via SysEx | Implement full SysEx patch encode/decode early; test round-trip fidelity |
| USB device disappears mid-session | `UsbMidiManager` polls `getAvailableDevices()` on a 2s timer; queues unsent NRPNs |
| Mod matrix slots 13–16 Amounts reference own slot indices (recursive) | Validate destination before send; clamp to safe values |
| Take 5 ignores NRPNs while in Global menu | Document in UI; send "exit menu" keypress workaround if CC exists |
| VST3 on macOS requires notarized binary | Use JUCE Projucer or CMake with code signing target from Phase 5 |

---

## Immediate Next Steps

1. **Get exact NRPN numbers**: Send SysEx identity request to Take 5 over USB and
   capture the dump. Request MIDI implementation PDF from Sequential.
2. **Set up JUCE**: `brew install juce` or clone JUCE repo, create CMake project.
3. **Prototype UsbMidiManager**: Quick CLI Python prototype (`python-rtmidi`) to
   validate NRPN writes and SysEx round-trips before touching the VST3 layer.
4. **Confirm SysEx format**: Dump a preset from the Take 5 and decode the bytes
   to map sequencer/mod matrix offsets within the patch data.
