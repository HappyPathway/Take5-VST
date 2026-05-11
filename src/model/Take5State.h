#pragma once

#include <cstdint>
#include <cstring>
#include <array>

// ─────────────────────────────────────────────────────────────────────────────
// Mod matrix
// ─────────────────────────────────────────────────────────────────────────────

struct ModSlot {
    uint8_t source;       // 0–19  (see PLAN.md Sources table)
    uint8_t destination;  // 0–55  (see PLAN.md Destinations table)
    uint8_t amount;       // 0–254, 127 = zero (bipolar)
};

// ─────────────────────────────────────────────────────────────────────────────
// Step sequencer
// ─────────────────────────────────────────────────────────────────────────────

struct SeqNote {
    uint8_t midiNote  = 0xFF; // 0xFF = empty/rest
    uint8_t velocity  = 100;
    bool    isTie     = false;
};

struct SeqStep {
    std::array<SeqNote, 5> notes;
    uint8_t noteCount = 0;    // 0 = rest
    bool    isRest    = false;
};

struct SequencerState {
    std::array<SeqStep, 64> steps;
    uint8_t stepCount   = 16;
    uint8_t currentStep = 0;
    bool    isPlaying   = false;
    bool    isRecording = false;
};

// ─────────────────────────────────────────────────────────────────────────────
// Full plugin state  (mirrors hardware NRPN-addressable parameters)
// ─────────────────────────────────────────────────────────────────────────────

struct Take5State {
    // Oscillators
    uint8_t  osc1Octave      = 2;       // 0–4  (2 = centre, 0 semitone detune)
    uint16_t osc1Pitch       = 700;     // 0–1400 (700 = 0 semitones)
    uint8_t  osc1Shape       = 0;
    uint8_t  osc2Octave      = 2;
    uint16_t osc2Pitch       = 700;
    uint8_t  osc2Shape       = 0;
    bool     oscSync         = false;

    // Mixer
    uint8_t  osc1Level       = 127;
    uint8_t  osc1SubLevel    = 0;
    uint8_t  osc2Level       = 0;
    uint8_t  oscFm           = 0;
    uint8_t  noiseLevel      = 0;

    // Filter
    uint16_t cutoff          = 1023;    // 14-bit, 0–1023
    uint8_t  resonance       = 0;
    uint8_t  drive           = 0;
    uint8_t  env1ToFilter    = 127;     // bipolar, 127 = 0
    uint8_t  filterKeyTrack  = 0;

    // Envelope 1
    uint8_t  env1Attack      = 0;
    uint8_t  env1Decay       = 64;
    uint8_t  env1Sustain     = 64;
    uint8_t  env1Release     = 32;

    // Envelope 2
    uint8_t  env2Attack      = 0;
    uint8_t  env2Decay       = 64;
    uint8_t  env2Sustain     = 64;
    uint8_t  env2Release     = 32;
    uint8_t  env2Amount      = 0;

    // LFO 1
    uint8_t  lfo1Rate        = 64;
    uint8_t  lfo1Amount      = 0;
    uint8_t  lfo1Shape       = 0;

    // LFO 2
    uint8_t  lfo2Rate        = 64;
    uint8_t  lfo2Amount      = 0;
    uint8_t  lfo2Shape       = 0;

    // Effects
    uint8_t  fxTime          = 64;
    uint8_t  fxMix           = 0;
    uint8_t  reverbMix       = 0;
    uint8_t  reverbDecay     = 64;

    // Performance
    uint8_t  overdrive       = 0;
    uint8_t  vintage         = 0;
    uint8_t  glideRate       = 0;

    // Modulation matrix
    std::array<ModSlot, 16> modMatrix = {};

    // Step sequencer
    SequencerState sequencer;

    // Patch metadata
    char    programName[21]  = {};  // 20 chars + null
    uint8_t bankNumber       = 0;
    uint8_t programNumber    = 0;

    Take5State() { std::memset(programName, 0, sizeof(programName)); }
};
